#ifndef DOTR_NATIVE_SCENE_H
#define DOTR_NATIVE_SCENE_H

#include "card_popup.h"

/* Source opacity is fixed point, with 128 representing full coverage. */
typedef struct {
    unsigned char red, green, blue, opacity;
} dotr_fade_color_t;

/* Only for the final, ordered screen layers. Loading draws its atlas
 * AFTER its fades, so those sprites must never be suppressed here. */
static inline int dotr_scene_hidden(const dotr_fade_color_t *fades, unsigned count) {
    for(unsigned i=0;i<count;++i)
        if(fades[i].opacity==128) return 1;
    return 0;
}

/* The scene copies the color before returning. */
int dotr_native_display_open(void);
int dotr_native_game_open(void);
void dotr_text_finish_effect_requests(void);
/* Service file and VMU work and wait for the authored game field.
 * The movie preroll shares this wait without consuming a scene bank. */
unsigned dotr_native_game_bank(void);
int dotr_native_game_flip(void);
int dotr_native_display_active(void);
int dotr_native_copy_shown_frame(unsigned short *dst);
int dotr_debug_panel(int mode, int frame, int step, int row, int value);
void dotr_debug_panel_close(void);
int dotr_native_present(unsigned bank);
int dotr_native_flip(unsigned visible_bank);
int dotr_native_fade(const dotr_fade_color_t *color);
/* Observe the current authored fades without advancing their clocks. */
int dotr_fade_covers_screen(void);
int dotr_game_boot_dialogs(dotr_card_popups_t *popups);
int dotr_native_boot_record(const dotr_card_popups_t *popups, unsigned tick);
int dotr_apply_game_view(int index);
int dotr_native_world_accepts(int mode);
int dotr_native_world_before_view(int mode);
/* One preparation step. Positive means resume the same draw without
 * advancing game state. Only zero has a frame available for fade/flip. */
int dotr_native_world_record(int mode);
__attribute__((noreturn)) void dotr_native_unsupported(const char *operation);
#endif
