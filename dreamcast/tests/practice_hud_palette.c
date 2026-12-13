/* Run the actual Practice invalidation and frame rebind on a controlled CLUT. */
#include "../graphics/practice_world.c"

static volatile unsigned errors, checks;
static uint32_t clut[1024], saved[1024];
static unsigned writes;
static bool fail_lesson;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)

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
