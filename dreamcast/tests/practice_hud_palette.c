/* Run the actual Practice invalidation and frame rebind on a controlled CLUT. */
#include "../graphics/practice_world.c"

static volatile unsigned errors, checks;
static uint32_t clut[1024], saved[1024];
static unsigned writes;
static bool fail_lesson;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)

static _Alignas(32) unsigned char snapshot[64];
static unsigned copies, freed;
static dotr_duel_hand_media_t hand;
static unsigned hints, warmed;
void dotr_practice_actor_warm(void) {
    CHECK(installed->pending == NULL && installed->scratch_frame);
    CHECK(hints == ++warmed);
}
unsigned dotr_duel_dealt_rows(uint16_t rows[5]) {
    rows[0] = 42;
    return 1;
}
void dotr_duel_hand_media_hint(dotr_duel_hand_media_t *owner, const uint16_t rows[5], unsigned count) {
    CHECK(owner == &hand && count == 1 && rows[0] == 42);
    CHECK(installed->pending == NULL && installed->scratch_frame);
    ++hints;
}
void *aligned_alloc(size_t align, size_t bytes) {
    if(align!=32 || bytes!=64 || copies!=freed) return NULL;
    ++copies;
    return snapshot;
}
void free(void *ptr) {
    if(!ptr) return;
    CHECK(ptr == snapshot && freed < copies);
    ++freed;
}
int dotr_practice_world_frame_retire(dotr_practice_world_frame_t *frame, bool close) {
    CHECK(frame->ready && !close);
    frame->ready = false;
    return 0;
}

void pvr_set_pal_format(pvr_palfmt_t fmt) { CHECK(fmt == PVR_PAL_ARGB8888); }

int pvr_set_pal_entries(uint32_t start, const uint32_t *values, size_t count) {
    ++writes;
    if(start >= 1024 || count > 1024 - start) {
        ++errors;
        return -1;
    }
    if(start == 800 && fail_lesson) {
        errno = EIO;
        return -1;
    }
    memcpy(clut + start, values, count * sizeof(*values));
    return 0;
}

__attribute__((noinline)) void hud_palette_done(void) { __asm__ volatile(""); }

int main(void) {
    static dotr_practice_world_t world;
    static dotr_duel_window_media_t media;
    static dotr_practice_hud_frame_t frame;
    installed = &world;
    /* Alternate through more than two flips with space for one snapshot. */
    static _Alignas(32) uint32_t scratch[16];
    world.armed = world.copy_packets = true;
    world.sources.cards = &hand;
    for(unsigned i=0; i<12; ++i) {
        unsigned bank = i & 1;
        CHECK(!preserve_packets(&world));
        for(unsigned j=0;j<16;++j) scratch[j]=100*i+j;
        world.pending=&world.frames[bank];
        world.pending->ready=true;
        world.pending->spans[0]=(dotr_world_span_t){scratch,32};
        world.pending->spans[3]=(dotr_world_span_t){scratch+8,32};
        const void *handle=NULL;
        CHECK(!capture(1,&handle) && handle==world.scratch_frame && !world.published[bank]);
        CHECK(hints == i+1 && warmed == i+1);
        if(i==0) {
            world.frames[0].spans[3].bytes=31;
            CHECK(preserve_packets(&world)==-EINVAL && world.scratch_frame==handle &&
                  !world.published[0] && world.frames[0].spans[0].packets==scratch);
            world.frames[0].spans[3].bytes=32;
        }
        for(unsigned j=i ? i-1 : 0;j<=i;++j) {
            CHECK(*(const uint32_t *)world.frames[j&1].spans[0].packets==100*j);
            CHECK(*(const uint32_t *)world.frames[j&1].spans[3].packets==100*j+8);
        }
        if(i) {
            CHECK(world.published[bank^1] == snapshot && copies == freed + 1);
            CHECK(preserve_packets(&world)==-ENOMEM && world.scratch_frame==handle &&
                  world.frames[bank].spans[0].packets==scratch);
            release(&world.frames[bank^1]);
            CHECK(!world.failure && copies == freed && world.live == (1u << bank));
        }
    }
    release(world.scratch_frame);
    CHECK(!world.live && !world.scratch_frame && !world.failure && freed == 11);
    static _Alignas(32) uint8_t layers[256];
    dotr_practice_world_frame_t *covered=&world.frames[0];
    covered->ui=(dotr_field_packet_buffer_t){layers,sizeof layers,sizeof layers};
    covered->spans[0]=(dotr_world_span_t){scratch,32};
    covered->dialog.capture.fade=128;
    CHECK(!dotr_practice_trim_reveal(covered,32));
    covered->dialog.capture.turn_reveal=true;
    covered->dialog.capture.fade=124;
    CHECK(!dotr_practice_trim_reveal(covered,32));
    covered->dialog.capture.fade=128;
    covered->blur_level=1;
    CHECK(!dotr_practice_trim_reveal(covered,32));
    covered->blur_level=0;
    CHECK(!dotr_practice_trim_reveal(covered,sizeof layers) && covered->spans[0].bytes==32);
    CHECK(dotr_practice_trim_reveal(covered,32));
    CHECK(covered->spans[DOTR_WORLD_ORDERED_UI].packets==layers+32 &&
          covered->spans[DOTR_WORLD_ORDERED_UI].bytes==224);
    for(unsigned i=0;i<DOTR_WORLD_LIST_COUNT;++i)
        if(i!=DOTR_WORLD_ORDERED_UI) CHECK(!covered->spans[i].bytes);
    memset(&world,0,sizeof(world));
    world.sources.windows = &media;
    media.assets.frames[0] = frame.media.windows.generation = 7;
    frame.windows = &media;
    frame.ready = media.with_panels = true;
    frame.media.materials = &media.panel_materials;
    media.digit_bank = 48;
    media.button_bank = 49;
    media.lesson.vram = (pvr_ptr_t)32;
    media.assets.palette[0] = 0xff113355;
    media.digit_palette[1] = 0xff884422;
    CHECK(!dotr_practice_hud_frame_activate(&frame) && writes == 4);
    CHECK(clut[0] == media.assets.palette[0] && clut[769] == media.digit_palette[1]);
    CHECK(memcmp(clut + 784, saved, 64) && memcmp(clut + 800, saved, 64));
    memcpy(saved, clut, sizeof(saved));
    for(unsigned i = 0; i < 60; ++i)
        CHECK(!dotr_practice_hud_frame_activate(&frame) && writes == 4);
    frame.media.windows.generation = 8;
    CHECK(dotr_practice_hud_frame_activate(&frame) == -ESTALE && writes == 4);
    frame.media.windows.generation = 7;

    media.spark_tint = media.slash_tint = 0x01224455;
    media.positive_numeral_active = true;
    invalidate_palette();
    CHECK(!media.assets.active && !media.panel_palettes_active && writes == 4);
    memset(clut, 0, sizeof(clut));
    /* The actor RTT can reclaim its own banks before the HUD is submitted. */
    CHECK(!dotr_duel_windows_activate(&media.assets, 7) && writes == 5);
    fail_lesson = true;
    CHECK(dotr_practice_hud_frame_activate(&frame) == -EIO && writes == 8);
    CHECK(media.assets.active && !media.panel_palettes_active);
    fail_lesson = false;
    CHECK(!dotr_practice_hud_frame_activate(&frame) && writes == 11);
    CHECK(!memcmp(clut, saved, sizeof(saved)));
    CHECK(!media.positive_numeral_active && !media.spark_tint && !media.slash_tint);
    CHECK(!dotr_practice_hud_frame_activate(&frame) && writes == 11);
    hud_palette_done();
    return errors != 0;
}
