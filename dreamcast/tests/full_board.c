/* SH-4 simulator. Use real actor selection, PVR layouts and HUD ranges.
 * Model admission only: no pixels, device transfers or ticket timing. */
#include "practice_world.h"
#include "practice_palette.h"
#include "practice_palette.inc"
#include "../graphics/practice_actor_slot.c"
#include "../graphics/duel_window_media.c"
#include "board_limits.inc"
#include <kos/mutex.h>
#include <stdio.h>

static volatile unsigned checks, errors, first, actors, hud, total, reads;
static volatile unsigned failing_id, image, actual, predicted, max_over;
static volatile int status;
enum { PVR_BANKS = 3814656 };
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first=__LINE__; ++errors; } } while(0)
static unsigned used;
static volatile unsigned available, largest, after_swap, after_summon;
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
void __wrap_free(void *p) { (void)p; ++errors; }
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
        ++reads;
    }
    return 0;
}
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t verify) {
    (void)r; (void)verify; return -EIO;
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
            dotr_actor_extents+plan->surface[i].extent;
        int rc = load_texture(&state,i,e);
        if(rc != -EAGAIN && !status) { failing_id=p; image=i; status=rc; }
        CHECK(rc==-EAGAIN);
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
        /* During the catalog sweep only, simulate completed publication
         * so the next booking must hit the immutable resource. */
        if(mode==SINGLE) {
            actor_texture_t *entry = state.pending_texture;
            entry->next = resident_textures;
            resident_textures = entry;
            bind_texture(&state,i,entry);
        }
        state.pending_texture=NULL;
    }
}

__attribute__((noinline)) void result(void) { __asm__ volatile(""); }
int main(void) {
    pvr_mem_initialize((pvr_ptr_t)(PVR_RAM_INT_BASE+PVR_BANKS), 8*1024*1024-PVR_BANKS);
    for(unsigned j=0; j<sizeof(practice_profiles)/sizeof(*practice_profiles); ++j) {
        if(!practice_profiles[j].count) continue;
        for(unsigned i=0; i<sizeof(limits)/sizeof(*limits); ++i) {
            pvr_mem_reset();
            actor(i, 20, j, SINGLE);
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
    for(unsigned i=0;i<12;++i) actor(board_largest[i], i<2 ? 30+i : 18+i, 0, FULL);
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
    /* Conservative: charge the extra summon even if it's among the twelve. */
    actor(DOTR_SUMMON_PHYSICAL, DOTR_SUMMON_SLOT, 0, FULL);
    CHECK(!pvr_mem_get_pressure(&pressure));
    after_summon=pressure.available;
    result();
    return errors!=0;
}
