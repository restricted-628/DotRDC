#include "battle_texture_transfer.h"
#include "ready_texture_read.h"
#ifdef DOTR_TEST_ASSET_HASHES
#include "sha256.h"
#endif

#ifdef DOTR_TEST_ASSET_HASHES
static int verify_palette(const void *src, size_t size, const uint8_t want[32]) {
    dotr_ram_sha256_t state;
    uint8_t hash[32];
    dotr_ram_sha256_init(&state);
    dotr_ram_sha256_update(&state, src, size);
    dotr_ram_sha256_final(&state, hash);
    return !memcmp(want, hash, sizeof(hash));
}
#else
#define verify_palette NULL
#endif

int dotr_battle_texture_begin(dotr_battle_texture_transfer_t *t, const dotr_battle_texture_plan_t *p,
        unsigned model, unsigned slot, pvr_ptr_t backing, size_t capacity,
        uint32_t *palette, size_t palette_bytes) {
    if(!t || !p || !backing || ((uintptr_t)backing & 31u)) return -EINVAL;
    if(t->plan) return -EBUSY;
    const dotr_battle_image_t *i = dotr_battle_image_lookup(p,model,slot);
    if(!i) return -ENOENT;
    if(!i->bands || i->first_band+i->bands>p->extent_count || i->format>DOTR_BTX_PAL8)
        return -EBADMSG;
    if(i->format==DOTR_BTX_PAL8) {
        if(!palette || ((uintptr_t)palette&31u) || palette_bytes<1024) return -EINVAL;
        if(i->palette>=p->extent_count || p->extents[i->palette].logical_bytes!=1024)
            return -EBADMSG;
    } else if(i->palette!=UINT16_MAX) return -EBADMSG;
    size_t total=0, stored=0;
    for(unsigned n=0;n<i->bands;++n) {
        const dotr_model_extent_t *e = &p->extents[i->first_band+n];
        if(!e->logical_bytes || e->stored_bytes>32768 || e->logical_bytes>e->stored_bytes ||
           (n+1<i->bands && e->logical_bytes!=e->stored_bytes)) return -EBADMSG;
        total+=e->logical_bytes;
        stored+=e->stored_bytes;
    }
    if(stored>capacity) return -ENOSPC;
    pvr_txr_surface_t surface={0};
    int rc=i->format==DOTR_BTX_VQ1555 ?
        pvr_txr_surface_bind_vq(&surface,backing,capacity,i->width,i->height,
                               PVR_TXR_SURFACE_ARGB1555,256-i->index_base,false) :
        pvr_txr_surface_bind(&surface,backing,capacity,i->width,i->height,
            i->format==DOTR_BTX_PAL8 ? PVR_TXR_SURFACE_PAL8BPP : PVR_TXR_SURFACE_ARGB1555,
            PVR_TXR_SURFACE_TWIDDLED,false);
    if(rc<0) return errno ? -errno : -EIO;
    if(surface.byte_size!=total) return -EBADMSG;
    t->plan=p; t->image=i; t->pending=surface; t->palette=palette;
    return 0;
}

int dotr_battle_texture_poll(dotr_battle_texture_transfer_t *t) {
    if(!t || !t->plan || t->closing) return -EINVAL;
    if(t->error || t->ready) return t->error;
    const dotr_battle_image_t *i=t->image;
    if(t->band<i->bands) {
        const dotr_model_extent_t *e=&t->plan->extents[i->first_band+t->band];
        int rc=dotr_ready_texture_step(&t->disc,"/cd/DATA/BATLFX.PVR",
                                       t->plan->package_bytes,e,&t->pending,t->offset);
        if(rc) return rc==-EAGAIN ? rc : (t->error=rc);
        t->offset+=e->stored_bytes;
        if(++t->band<i->bands || i->format==DOTR_BTX_PAL8) return -EAGAIN;
    }
    if(i->format==DOTR_BTX_PAL8) {
        int rc;
        if(!t->generation) {
            rc=dotr_model_begin(&t->palette_reader,"DATA/BATLFX.PVR",t->plan->package_bytes,
                &t->plan->extents[i->palette],t->palette,1024,verify_palette,&t->generation);
            return rc ? (t->error=rc) : -EAGAIN;
        }
        rc=dotr_model_poll(&t->palette_reader,t->generation);
        if(rc) return rc==-EAGAIN ? rc : (t->error=rc);
        rc=dotr_model_discard(&t->palette_reader,t->generation);
        if(rc) return t->error=rc;
        t->generation=0;
    }
    t->ready=true;
    return 0;
}

int dotr_battle_texture_take(dotr_battle_texture_transfer_t *t,pvr_txr_surface_t *dst) {
    if(!t || !t->plan || !dst || dst==&t->pending || dst->vram || t->closing) return -EINVAL;
    if(!t->ready) return t->error ? t->error : -EAGAIN;
    *dst=t->pending;
    *t=(dotr_battle_texture_transfer_t){0};
    return 0;
}

int dotr_battle_texture_abort(dotr_battle_texture_transfer_t *t) {
    if(!t) return -EINVAL;
    if(!t->plan) return 0;
    t->closing=true;
    int rc=dotr_ready_texture_drain(&t->disc);
    if(rc) return rc;
    if(t->generation) {
        rc=dotr_model_cancel(&t->palette_reader,t->generation);
        if(rc<0 && rc!=-EALREADY && rc!=-EAGAIN && rc!=-EBUSY) {
            /* A callback may already have won cancellation. Discard only once
             * it is terminal; polling here could enqueue a fresh sector. */
            if(t->palette_reader.file_ticket) return -EAGAIN;
        }
        rc=dotr_model_discard(&t->palette_reader,t->generation);
        if(rc) return rc==-EBUSY ? -EAGAIN : rc;
    }
    pvr_txr_surface_release(&t->pending); /* borrowed VRAM */
    *t=(dotr_battle_texture_transfer_t){0};
    return 0;
}
