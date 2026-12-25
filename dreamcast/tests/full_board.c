/* SH-4 simulator. Use real actor selection, PVR layouts and HUD ranges.
 * Model admission only: no pixels, device transfers or ticket timing. */
#include "practice_world.h"
#include "practice_palette.h"
#include "practice_palette.inc"
#include "../graphics/practice_actor_slot.c"
#include "../graphics/duel_window_media.c"
#include "board_limits.inc"
#include <kos/mutex.h>
#include "dreamcast/file_disc.h"
#include <stdio.h>

static volatile unsigned checks, errors, first, actors, hud, total, reads;
static volatile unsigned failing_id, image, actual, predicted, max_over;
static volatile int status;
enum { PVR_BANKS = 3814656 };
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first=__LINE__; ++errors; } } while(0)
static unsigned used;
static volatile unsigned available, largest, after_swap, after_exodia_stress;
int dbglog_level;
int fprintf(FILE *stream, const char *fmt, ...) { (void)stream; (void)fmt; ++errors; return 0; }
int puts(const char *s) { (void)s; ++errors; return 0; }
int printf(const char *fmt, ...) { (void)fmt; ++errors; return 0; }
int mutex_lock_irqsafe(mutex_t *m) { (void)m; return 0; }
int mutex_unlock(mutex_t *m) { (void)m; return 0; }
static _Alignas(32) uint8_t heap[128*1024];
static size_t cursor;
void *__wrap_calloc(size_t n, size_t size) {
    size_t at = cursor;
    const size_t need = (n*size+31)&~31u;
    if(need>sizeof(heap)-cursor) return NULL;
    cursor += need;
    return heap+at;
}
/* A paged actor with controlled motion sectors. Use the ordinary range
 * reader, including its delayed cancellation and digest rejection paths. */
static actor_state_t unit;
/* Clip 0 has a short tail. Clip 1 adds a 128-key position channel and
 * an empty rotation channel; its two sectors must arrive in one ticket. */
enum { extra_track = 128 * 16 + 8 };
static _Alignas(32) uint8_t recipe[sizeof(field_actor_t)+2048], blocks[2][4096];
static unsigned allocated, cancelled;
static dotr_file_exact_complete_t done;
static void *reader;
static bool corrupt;
/* The fixture sectors are plain; no lane-decoder scratch is expected. */
void *malloc(size_t bytes) { (void)bytes; CHECK(0); return NULL; }
void *aligned_alloc(size_t align, size_t bytes) {
    CHECK(align==32 && (bytes==64 || bytes==4096));
    for(unsigned i=0; i<2; ++i)
        if(!(allocated & (1u<<i))) {
            allocated |= 1u<<i;
            return blocks[i];
        }
    return NULL;
}
void *realloc(void *p, size_t bytes) {
    CHECK((p==blocks[0] && bytes==32) || (p==blocks[1] && bytes==32+extra_track));
    return p==blocks[0] ? p : NULL; /* Allocation survives a refused shrink. */
}
void __wrap_free(void *p) {
    if(!p || p==recipe || p==&unit) return;
    unsigned bit = p==blocks[0] ? 1 : p==blocks[1] ? 2 : 0;
    CHECK(bit && (allocated&bit));
    allocated &= ~bit;
}
void dotr_practice_actor_mesh_close(dotr_practice_actor_mesh_t *mesh) { CHECK(!mesh); }
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r; CHECK(0); }
int dotr_file_read_exact_sectors(const char *path,unsigned size,unsigned off,void *dst,
        unsigned bytes,dotr_file_exact_complete_t cb,void *ctx,uint32_t *ticket) {
    CHECK(!done && !strcmp(path,dotr_actor_asset_path) && size==dotr_actor_asset_bytes);
    CHECK((off==0 && bytes==2048) || (off==2048 && bytes==4096 && dst==blocks[1]));
    memset(dst,0,bytes);
    uint32_t *words=dst;
    words[1]=3;
    if(off) words[56/4]=128;
    for(unsigned i=0; i<3; ++i) {
        words[2+4*i]=i;
        words[3+4*i]=i+1+off/2048;
    }
    done=cb; reader=ctx; *ticket=7;
    return 0;
}
int dotr_file_cancel_exact(uint32_t ticket) {
    CHECK(done && ticket==7);
    ++cancelled;
    return 0;
}
static int verify(const void *data,size_t bytes,const uint8_t digest[32]) {
    return !corrupt && bytes==(digest[0]==1 ? 56 : 56+extra_track) &&
        ((const uint32_t *)data)[3]==digest[0];
}
static void complete(int rc) {
    dotr_file_exact_complete_t cb=done;
    done=NULL;
    cb(reader,7,rc);
}
static void motion_test(void) {
    field_actor_t *f=(void *)recipe;
    dotr_actor_page_t *page=(void *)f->bytes;
    for(unsigned trial=0; trial<3; ++trial) {
        cancelled=0;
        dotr_practice_actor_slot_t slot={.state=&unit,.board=true};
        unit=(actor_state_t){.phase=READY,.field=f,.medium=1,.verify=verify};
        unit.view.plan=&f->plan;
        unit.view.resident=unit.resident;
        for(unsigned i=0; i<2; ++i) {
            f->plan.motion[i]=(dotr_actor_motion_extent_t){5+i,12,2};
            unit.view.motion[i].frames=12;
            page->extent[5+i]=(dotr_model_extent_t){.offset=i*2048,.logical_bytes=56+i*extra_track,
                .stored_bytes=2048*(1+i),.sha256={1+i}};
        }
        CHECK(dotr_practice_actor_slot_motion(&slot,2,1)==-ESTALE);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,4)==-ENODATA && !allocated);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,1)==-EAGAIN && done);
        complete(2048);
        corrupt=trial==2;
        int rc=dotr_practice_actor_slot_motion(&slot,1,1);
        if(corrupt) {
            CHECK(rc==-EBADMSG && !unit.resident_mask && unit.phase==FAILED);
            CHECK(!dotr_practice_actor_slot_close(&slot) && !allocated);
            continue;
        }
        CHECK(rc==-EAGAIN && !dotr_practice_actor_slot_motion(&slot,1,1));
        CHECK(unit.resident_mask==1 && !done && allocated==1);
        const dotr_practice_actor_view_t *held;
        uint32_t lease;
        CHECK(!dotr_practice_actor_slot_acquire(&slot,1,&held,&lease) && held==&unit.view);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,3)==-EAGAIN && done);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,2)==-EAGAIN && allocated==3);
        complete(4096);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,3)==-EAGAIN);
        CHECK(!dotr_practice_actor_slot_motion(&slot,1,3) && unit.resident_mask==3);
        CHECK(unit.resident[0].bytes==32 && unit.resident[1].bytes==32+extra_track);
        static actor_state_t copy;
        copy=(actor_state_t){.phase=READY,.field=f,.medium=2,.verify=verify};
        copy.view.plan=&f->plan;
        copy.view.resident=copy.resident;
        copy.view.motion[0].frames=12;
        dotr_practice_actor_slot_t peer={.state=&copy,.board=true};
        CHECK(!borrow_clip(&copy,0,page->extent+5));
        copy.medium=1;
        dotr_model_extent_t changed=page->extent[5];
        changed.sha256[1]++;
        CHECK(!borrow_clip(&copy,0,&changed));
        CHECK(dotr_practice_actor_slot_motion(&peer,1,1)==-EAGAIN && !done);
        CHECK(!dotr_practice_actor_slot_motion(&peer,1,1));
        CHECK(copy.resident[0].data==unit.resident[0].data);
        CHECK(!dotr_practice_actor_slot_motion(&slot,1,2) && allocated==3 && !done);
        CHECK(((const uint32_t *)copy.resident[0].data)[1]==(DOTR_ROTATION_PACKED|0x10003));
        dotr_practice_actor_slot_trim(&peer,2);
        CHECK(!dotr_practice_actor_slot_motion(&slot,1,2) && allocated==2 && !done);
        CHECK(dotr_practice_actor_slot_motion(&slot,1,1)==-EAGAIN && allocated==1);
        CHECK(dotr_practice_actor_slot_close(&slot)==-EAGAIN && cancelled==1 && allocated==1);
        CHECK(dotr_practice_actor_slot_acquire(&slot,1,&held,&lease)==-ENOENT);
        /* A replay lease and the range writer drain independently. Neither
         * ordering may allow replacement or send a second cancellation. */
        if(trial==0) {
            complete(-ECANCELED);
            CHECK(dotr_practice_actor_slot_close(&slot)==-EAGAIN && allocated==1);
            CHECK(!dotr_practice_actor_slot_release(&slot,lease));
        } else {
            CHECK(!dotr_practice_actor_slot_release(&slot,lease));
            CHECK(dotr_practice_actor_slot_close(&slot)==-EAGAIN && allocated==1 && done);
            /* SzFile reports cancellation even if the drive finished. */
            complete(-ECANCELED);
        }
        CHECK(!dotr_practice_actor_slot_close(&slot) && !allocated && !motion_owners);
        CHECK(cancelled==1 && dotr_practice_actor_slot_release(&slot,lease)==-ESTALE);
    }
}
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t __real_pvr_mem_malloc(size_t bytes);
pvr_ptr_t __wrap_pvr_mem_malloc(size_t bytes) {
    pvr_ptr_t p = __real_pvr_mem_malloc(bytes);
    used += (bytes+31)&~31u;
    CHECK(p && PVR_BANKS+used <= 8*1024*1024);
    return p;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path,
        size_t size, size_t offset, void *dst, size_t n, size_t capacity) {
    CHECK(dst && n && !(n%2048) && capacity>=n && !r->request);
    if(!strcmp(path,"/cd/DATA/BOARDVQ.BIN")) {
        CHECK(size==BOARD_VQ_BYTES && !(offset%2048) && offset+n<=size);
        CHECK(n<=65536);
        ++reads;
    }
    r->destination=dst; r->bytes=n; r->request=(void *)r;
    return 0;
}
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify) {
    (void)verify; r->request=NULL; return 0;
}
const dotr_duel_hud_chunk_t *dotr_duel_hud_chunk(unsigned n) {
    static const dotr_duel_hud_chunk_t palette = {0};
    CHECK(!n);
    return &palette;
}
static void windows(void) {
    static dotr_duel_window_media_t w = {
        .with_panels=true, .with_bases=true, .with_banner_font=true, .with_effects=true,
        .with_curse=true, .with_numerals=true, .with_sparks=true, .spark_palette_ready=true,
        .with_glow=true, .with_bolts=true, .with_hit=true, .with_activation=true
    };
    w.assets.practice = practice_profiles;
    for(w.chunk=0; w.chunk<media_chunks(&w); ++w.chunk) {
        unsigned count = w.chunk==glow_chunk(&w) ? DOTR_DUEL_GLOW_COUNT+1 : 1;
        for(w.glow_member=0; w.glow_member<count; ++w.glow_member) {
            direct_chunk_t c = direct_chunk(&w);
            if(!c.extent) continue; /* palette */
            CHECK(c.extent->stored_bytes && !(c.extent->stored_bytes%2048));
            hud += c.extent->stored_bytes;
            CHECK(pvr_mem_malloc(c.extent->stored_bytes) != NULL);
        }
    }
}

__asm__(".section .rodata.pages,\"a\"\n.balign 32\n_pages:\n"
        ".incbin \"" ACTOR_FILE "\"\n.text");
extern uint8_t pages[];
enum booking { SINGLE, REPEAT, FULL };
static void actor(unsigned p, unsigned slot, unsigned profile, enum booking mode) {
    static _Alignas(32) uint8_t memory[2][sizeof(field_actor_t)+6144];
    field_actor_t *f = (void *)memory[mode==REPEAT];
    actor_state_t state = {.palette=practice_profiles+profile,.medium=1};
    const dotr_practice_actor_plan_t *plan = NULL;
    for(unsigned i=0; i<sizeof(dotr_actor_plans)/sizeof(*dotr_actor_plans); ++i)
        if(dotr_actor_plans[i].physical_id==p) plan=dotr_actor_plans+i;
    if(!plan) {
        unsigned i=0;
        while(i<sizeof(field_pages)/sizeof(*field_pages) && field_pages[i].physical!=p) ++i;
        if(i==sizeof(field_pages)/sizeof(*field_pages)) { CHECK(0); return; }
        f->ref=field_pages+i;
        size_t n=f->ref->range.logical_bytes;
        if(n > 6144) { CHECK(0); return; }
        memcpy(f->bytes,pages+f->ref->range.offset,n);
        CHECK(!dotr_actor_page_open(&f->plan,f->ref,(void *)f->bytes,n));
        plan=&f->plan;
        state.field=f;
    }
    state.view.plan=plan;
    state.view.slot=slot;
    for(unsigned i=0;i<plan->surface_count;++i) {
        const dotr_model_extent_t *e = state.field ?
            ((dotr_actor_page_t *)f->bytes)->extent+DOTR_PAGE_IMAGES+i :
            DOTR_RANGE_PTR(dotr_actor_extents[plan->surface[i].extent]);
        int rc = load_texture(&state,i,e);
        if(rc != -EAGAIN && !status) { failing_id=p; image=i; status=rc; }
        CHECK(rc==-EAGAIN);
        if(mode!=REPEAT && state.surfaces[i] && state.surfaces[i]->run &&
           state.surfaces[i]->references==1) continue;
        if(mode==REPEAT || !state.pending_texture) {
            CHECK(!state.pending_texture && state.surfaces[i] && state.surfaces[i]->surface.vram &&
                  state.surfaces[i]->references>=2);
            if(mode!=REPEAT) {
                /* Some plans already alias a previous surface in the same actor. */
                unsigned prior=0;
                while(prior<i && state.surfaces[prior]!=state.surfaces[i]) ++prior;
                CHECK(prior<i);
            }
            continue;
        }
        CHECK(state.pending_texture && state.pending_texture->surface.vram);
        if(state.pending_texture && state.pending_texture->pair) {
            actor_pair_texture_t *pair=(void *)state.pending_texture;
            CHECK(pair->alternate.vram == (uint8_t *)pair->backing+pair->base.surface.byte_size);
        }
        do {
            CHECK(state.direct.request);
            rc = load_texture(&state,i,e);
            CHECK(rc==-EAGAIN);
        } while(state.direct.request);
        CHECK(!state.pending_texture && state.surfaces[i]);
    }
}

__attribute__((noinline)) void result(void) { __asm__ volatile(""); }
int main(void) {
    motion_test();
    pvr_mem_initialize((pvr_ptr_t)(PVR_RAM_INT_BASE+PVR_BANKS), 8*1024*1024-PVR_BANKS);
    for(unsigned j=0; j<sizeof(practice_profiles)/sizeof(*practice_profiles); ++j) {
        if(!practice_profiles[j].count) continue;
        for(unsigned i=0; i<sizeof(limits)/sizeof(*limits); ++i) {
            pvr_mem_reset();
            unsigned before=reads;
            actor(i, 20, j, SINGLE);
            if(i==156) CHECK(reads-before==1);
            if(used>limits[i] && used-limits[i]>max_over) {
                max_over=used-limits[i]; failing_id=i; actual=used; predicted=limits[i];
            }
            CHECK(used <= limits[i]);
            const unsigned original=used;
            actor(i, 30, j, REPEAT);
            CHECK(used==original);
            resident_textures=NULL;
            memset(heap,0,cursor);
            cursor = used = 0;
        }
    }
    reads = 0;
    pvr_mem_reset();
    CHECK(pvr_mem_malloc(16384)); /* loading */
    unsigned stage=0;
    for(unsigned i=0;i<sizeof(field_sizes)/sizeof(*field_sizes);++i) {
        CHECK(pvr_mem_malloc(field_sizes[i]));
        stage+=field_sizes[i];
    }
    windows();
    CHECK(pvr_mem_malloc(2*DOTR_PRACTICE_HAND_SLOTS*DOTR_SMALL_CARD_WORDS));
    CHECK(pvr_mem_malloc(2*DOTR_PRACTICE_FIELD_SLOTS*DOTR_FIELD_CARD_WORDS));
    unsigned before=used;
    /* The pack's twelve-largest bound includes every physical asset.
     * Exodia belongs to slot 32, not to either player's five monsters. */
    for(unsigned i=0;i<12;++i) {
        unsigned id=board_largest[i];
        if(id==DOTR_SUMMON_PHYSICAL) {
            unsigned best=0;
            for(unsigned j=0;j<sizeof(limits)/sizeof(*limits);++j) {
                unsigned k=0;
                while(k<12 && board_largest[k]!=j) ++k;
                if(k==12 && limits[j]>best) {
                    best=limits[j];
                    id=j;
                }
            }
            CHECK(best);
        }
        actor(id, i<2 ? 30+i : 18+i, 0, FULL);
    }
    actors=used-before;
    CHECK(reads && actors && actors<=BOARD_WORST_BYTES);
    const unsigned cards=2*(DOTR_PRACTICE_HAND_SLOTS*DOTR_SMALL_CARD_WORDS+
                            DOTR_PRACTICE_FIELD_SLOTS*DOTR_FIELD_CARD_WORDS);
    /* TA/color banks, stage, cards, atlas, two previews, battle pool,
     * four 256-square selections across two frames and allocator margin. */
    for(unsigned i=0;i<4;++i) CHECK(pvr_mem_malloc(16384)); /* previews + two pool textures */
    CHECK(pvr_mem_malloc(32768));
    for(unsigned i=0;i<4;++i) CHECK(pvr_mem_malloc(256*256*2));
    CHECK(pvr_mem_malloc(65536)); /* reserve beyond measured allocator overhead */
    total=PVR_BANKS+stage+cards+16384+2*16384+65536+4*256*256*2+65536+actors+hud;
    CHECK(total==PVR_BANKS+used);
    CHECK(total<=8*1024*1024);
    pvr_mem_pressure_t pressure;
    CHECK(!pvr_mem_get_pressure(&pressure));
    available=pressure.available;
    largest=pressure.largest_payload;
    CHECK(largest>=256*256*2);
    CHECK(pvr_mem_malloc(256*256*2)); /* one replacement before releasing old */
    CHECK(!pvr_mem_get_pressure(&pressure));
    after_swap=pressure.available;
    /* Stress only: keep the replacement and all twelve actors during the win effect. */
    actor(DOTR_SUMMON_PHYSICAL, DOTR_SUMMON_SLOT, 0, FULL);
    CHECK(!pvr_mem_get_pressure(&pressure));
    after_exodia_stress=pressure.available;
    result();
    return errors!=0;
}
