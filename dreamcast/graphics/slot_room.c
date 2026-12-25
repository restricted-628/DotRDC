#include "slot_room.h"
#include "ready_texture_read.h"
#include "gallery_window.h"
#include <stdlib.h>

/* Only allocate faces used by a visible strip. Frames share immutable rows
 * and release their individual references after last presentation/replay. */
enum { FACE_CAP=SLOT_FACES*DOTR_DUEL_WINDOWS_FRAMES };
struct dotr_slot_room {
    dotr_slot_materials_t materials;
    pvr_txr_surface_t sheets[SLOT_SHEETS];
    dotr_slot_face_t faces[FACE_CAP], *writing;
    dotr_vram_read_t read;
    unsigned loaded, pending_row;
};

static const dotr_model_extent_t extents[SLOT_SHEETS]={
    {0,67584,67584,{
        0xa6,0x1f,0x62,0x65,0x97,0xc4,0xa0,0xea,0x1e,0x54,0x90,0x1e,0x3e,0xac,0xe2,0x9e,
        0x2b,0x7b,0x24,0x14,0xce,0x4f,0x27,0xd8,0xe9,0xd9,0x0f,0x8a,0x1b,0x3c,0x5c,0xfc}},
    {67584,67584,67584,{
        0x92,0xc6,0x67,0xf4,0x37,0x27,0x9b,0x54,0x49,0x8c,0x80,0x08,0xca,0x71,0x6e,0xce,
        0x04,0x4e,0x36,0x03,0xa3,0x10,0x08,0x8a,0x5c,0x8b,0xe5,0xe6,0x62,0x98,0x90,0x85}},
    {135168,6144,6144,{
        0xf8,0x1b,0x85,0x60,0x7d,0x37,0x5a,0xdf,0x3d,0x35,0x84,0x2c,0xa8,0x3a,0xe2,0xd8,
        0x91,0x64,0xfa,0x20,0x44,0xca,0xcc,0xe2,0x34,0xb8,0x16,0xb3,0xac,0xa6,0x7f,0x0d}},
    {141312,6144,6144,{
        0x2a,0xfb,0x65,0x27,0x94,0x3b,0x3a,0x29,0x5f,0xca,0x2d,0xd5,0xd3,0x7a,0x56,0x45,
        0x37,0x47,0xf8,0x32,0x5b,0xa3,0xf3,0x1d,0xb9,0x3f,0x48,0x7f,0x13,0xa8,0xc1,0x1b}},
    {147456,6144,6144,{
        0x83,0xa7,0xe1,0x85,0x68,0x7c,0xce,0xbe,0x85,0x3a,0x30,0x32,0x12,0xef,0x9e,0x16,
        0xb2,0x33,0x06,0xf6,0x2d,0x53,0xfb,0xce,0xee,0xa2,0xc5,0xc0,0x45,0x04,0xc1,0x45}},
};

static int error(void) { return errno ? -errno : -EIO; }

static void material(pvr_poly_hdr_t *out,const pvr_txr_surface_t *s,bool add,bool repeat) {
    pvr_poly_cxt_t c;
    if(s) {
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(s),
                         s->width,s->height,s->vram,PVR_FILTER_NONE);
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp=repeat ? PVR_UVCLAMP_NONE : PVR_UVCLAMP_UV;
    } else pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.gen.shading=PVR_SHADE_GOURAUD;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.blend.src=PVR_BLEND_SRCALPHA;
    c.blend.dst=add ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(out,&c);
}

int dotr_slot_poll(dotr_slot_room_t **room) {
    if(!*room) {
        *room=aligned_alloc(32,(sizeof(**room)+31u)&~31u);
        if(!*room) return -ENOMEM;
        memset(*room,0,sizeof(**room));
    }
    dotr_slot_room_t *r=*room;
    if(r->loaded==SLOT_SHEETS) return 0;
    unsigned i=r->loaded, side=i<2 ? 512 : 128;
    pvr_txr_surface_t *s=&r->sheets[i];
    if(!s->vram && pvr_txr_surface_alloc(s,side,side,PVR_TXR_SURFACE_ARGB1555,
                                         PVR_TXR_SURFACE_VQ,false)<0) return error();
    int rc=dotr_ready_texture_step(&r->read,"/cd/UI/SLOT.PVR",153600,&extents[i],s,0);
    if(rc) return rc;
    material(&r->materials.sheet[i],s,false,i>=2);
    if(++r->loaded<SLOT_SHEETS) return -EAGAIN;
    material(&r->materials.eye,&r->sheets[0],true,false);
    material(&r->materials.lamp,&r->sheets[1],true,false);
    material(&r->materials.shade,NULL,false,false);
    material(&r->materials.flare,NULL,true,false);
    return 0;
}

const dotr_slot_materials_t *dotr_slot_materials(const dotr_slot_room_t *r) {
    return r && r->loaded==SLOT_SHEETS ? &r->materials : NULL;
}

static int pin(dotr_slot_room_t *r,unsigned row,const uint32_t *checksums,dotr_slot_face_t **out) {
#ifndef DOTR_TEST_ASSET_HASHES
    (void)checksums;
#endif
    if(row>=DOTR_PICTURE_COUNT) return -ERANGE;
    dotr_slot_face_t *face=r->writing;
    if(face) {
        if(r->pending_row!=row) return -EBUSY;
        int rc=dotr_vram_read_poll(&r->read,NULL);
        if(rc==-EAGAIN) return rc;
        r->writing=NULL;
        if(rc) return rc;
#ifdef DOTR_TEST_ASSET_HASHES
        if(dotr_gallery_vram_crc32(face->surface.vram)!=checksums[row]) return -EBADMSG;
#endif
        face->row=row;
        material(&face->header,&face->surface,false,false);
    } else {
        for(unsigned i=0;i<FACE_CAP;++i) {
            dotr_slot_face_t *p=&r->faces[i];
            if(p->surface.vram && p->row==row) { face=p; break; }
            if(!p->refs && !face) face=p;
        }
        if(!face) return -EBUSY;
        pvr_txr_surface_t *s=&face->surface;
        if(!s->vram || face->row!=row) {
            if(!s->vram && pvr_txr_surface_alloc(s,256,256,PVR_TXR_SURFACE_ARGB1555,
                                                  PVR_TXR_SURFACE_VQ,false)<0) return error();
            if(s->byte_size!=DOTR_PICTURE_BYTES) return -ERANGE;
            face->row=DOTR_PICTURE_COUNT;
            int rc=dotr_vram_read_range_begin(&r->read,"/cd/DATA/PICTURE.VQ",
                    DOTR_PICTURE_COUNT*DOTR_PICTURE_BYTES,row*DOTR_PICTURE_BYTES,
                    s->vram,DOTR_PICTURE_BYTES,s->capacity);
            if(rc) return rc==-EBUSY ? -EAGAIN : rc;
            r->writing=face;
            r->pending_row=row;
            return -EAGAIN;
        }
    }
    ++face->refs;
    *out=face;
    return 0;
}

int dotr_slot_prepare(dotr_slot_room_t *r,dotr_slot_bank_t *b,const uint32_t *checksums) {
#ifdef DOTR_TEST_ASSET_HASHES
    if(!checksums) return -EINVAL;
#endif
    if(!dotr_slot_materials(r) || !b) return -EINVAL;
    if(!b->captured) {
        int rc=dotr_slot_capture(&b->frame);
        if(rc) return rc;
        b->captured=true;
    }
    for(unsigned i=0;i<12;++i) {
        const dotr_slot_card_t *card=&b->frame.reels[i/4].cards[i%4];
        if(!card->height || b->faces[i]) continue;
        int rc=pin(r,card->card,checksums,&b->faces[i]);
        if(rc) return rc;
    }
    if(b->frame.dialog && !b->faces[12])
        return pin(r,b->frame.reward,checksums,&b->faces[12]);
    return 0;
}

int dotr_slot_drain(dotr_slot_room_t *r) {
    if(!r) return 0;
    int rc=dotr_ready_texture_drain(&r->read);
    if(!rc) r->writing=NULL;
    return rc;
}

void dotr_slot_release(dotr_slot_bank_t *bank) {
    for(unsigned i=0;i<SLOT_FACES;++i)
        if(bank->faces[i]) --bank->faces[i]->refs;
    *bank=(dotr_slot_bank_t){0};
}

int dotr_slot_close(dotr_slot_room_t **room) {
    dotr_slot_room_t *r=*room;
    if(!r) return 0;
    int rc=dotr_slot_drain(r);
    if(rc) return rc;
    for(unsigned i=0;i<FACE_CAP;++i)
        if(r->faces[i].refs) return -EBUSY;
    for(unsigned i=0;i<FACE_CAP;++i)
        if(r->faces[i].surface.vram) pvr_txr_surface_release(&r->faces[i].surface);
    for(unsigned i=0;i<SLOT_SHEETS;++i)
        if(r->sheets[i].vram) pvr_txr_surface_release(&r->sheets[i]);
    free(r);
    *room=NULL;
    return 0;
}
