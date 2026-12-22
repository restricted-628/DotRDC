#ifndef DOTR_DUEL_WINDOW_MEDIA_H
#define DOTR_DUEL_WINDOW_MEDIA_H

#include "duel_window_assets.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif
#include "duel_player_panel_draw.h"
#include "duel_leader_base_draw.h"
#include "duel_hud_io.h"
#include "vram_read.h"

enum { DOTR_DUEL_LESSON_BANK = 50 };

enum {
    DOTR_DUEL_FX_SURFACE_CLASH,
    DOTR_DUEL_FX_SURFACE_DEFEAT,
    DOTR_DUEL_FX_SURFACE_COUNT,
    DOTR_DUEL_FX_COLORS = 33,
    DOTR_DUEL_CURSE_FRAMES = 2,
    DOTR_DUEL_CURSE_COLORS = 127,
    DOTR_DUEL_SPARK_COLORS = 31,
    DOTR_DUEL_GLOW_ROTATED = 0,
    DOTR_DUEL_GLOW_RING,
    DOTR_DUEL_GLOW_RADIAL,
    DOTR_DUEL_GLOW_SLASH,
    DOTR_DUEL_GLOW_CREST,
    DOTR_DUEL_GLOW_BOARD0, DOTR_DUEL_GLOW_BOARD1,
    DOTR_DUEL_GLOW_MOTES,
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    DOTR_DUEL_GLOW_HOMING,
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    DOTR_DUEL_GLOW_SEAL_BOARDS, DOTR_DUEL_GLOW_SEAL_CELLS,
#endif
    DOTR_DUEL_GLOW_COUNT,
};

/* 81–111 is shared with the later curse action. Record the actual
 * sampled effect per frame, including when a retained bank is replayed. */
typedef struct {
    uint8_t rgb[3];
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    uint8_t seal; /* 1: C518, 2: C533 */
#endif
    bool positive_numeral;
    bool slash, curse, terrain_tint, bolt_tint, crush_tint, activation_tint, reveal_tint, wave_tint;
} dotr_duel_effect_palette_t;

typedef struct {
    dotr_duel_window_assets_t assets;
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
#ifdef DOTR_SCENE_BANKS
    dotr_scene_writer_t writer;
#endif
    void *staging;
    uint32_t transfer, generation, medium;
    unsigned chunk, glow_member;
    pvr_ptr_t spark_backing, radial_backing;
    int failure;
    bool closing, cancel_requested, reader_leased, spark_palette_ready;
    bool with_panels, panel_materials_ready, panel_palettes_active, with_bases, with_banner_font;
    bool with_effects, with_clash_atlas, with_curse, with_numerals, with_sparks, with_glow;
    bool with_activation, positive_numeral_active, with_bolts, with_hit;
    uint32_t spark_tint, slash_tint;
    unsigned digit_bank, button_bank, base_bank;
    bool deck_font;
    uint8_t portrait_part; /* 0: packed pair, 1/2: individual left/right face */
    int16_t portrait_rows[2];
    const dotr_model_extent_t *later_portraits;
    pvr_filter_mode_t base_filter;
    pvr_uv_clamp_t base_clamp;
    pvr_txr_surface_t digits, portraits, guide, bases, banner_font, controller, lesson;
    pvr_txr_surface_t effects[DOTR_DUEL_FX_SURFACE_COUNT];
    pvr_txr_surface_t curse[DOTR_DUEL_CURSE_FRAMES];
    pvr_txr_surface_t numerals, sparks, glow[DOTR_DUEL_GLOW_COUNT], bolts, hit, activation_ring;
    uint32_t digit_palette[16], base_palette[256];
    uint32_t effect_palette[DOTR_DUEL_FX_COLORS];
    uint32_t curse_palette[DOTR_DUEL_CURSE_COLORS];
    uint32_t numeral_palette[16], spark_palette[DOTR_DUEL_SPARK_COLORS];
    dotr_duel_panel_materials_t panel_materials;
    dotr_duel_leader_material_t base_material;
} dotr_duel_window_media_t;

typedef struct {
    dotr_duel_window_view_t windows;
    const dotr_duel_panel_materials_t *materials;
    const dotr_duel_leader_material_t *bases;
    /* Indexed by DOTR_DUEL_FX_SURFACE_*. Covered by windows.generation. */
    const pvr_txr_surface_t *effects;
    /* The two locally clamped C500 cells in authored animation order. */
    const pvr_txr_surface_t *curse;
    const pvr_txr_surface_t *numerals, *sparks, *glow, *bolts, *hit, *activation_ring;
} dotr_duel_panel_frame_t;

/* Begin and tick on the SzFile owner thread outside SzFile_DoRequestS.
 * The caller passes one admitted medium token and a digest verifier.
 * The ready result publishes the complete texture pair atomically. */
int dotr_duel_window_media_begin(dotr_duel_window_media_t *owner, uint32_t medium, unsigned first_bank);
/* Prefer prepacked lesson pairs; with the deck index the HUD can also
 * compose two live portrait rows directly in one texture. Invalid rows
 * are refused before allocating or starting either transfer. */
int dotr_duel_window_media_begin_practice(dotr_duel_window_media_t *owner, uint32_t medium,
                                         unsigned first_bank, unsigned digit_bank, unsigned button_bank,
                                         const int16_t portrait_rows[2],
                                         const struct dotr_practice_palette *profile);
/* Select the third PAL8 bank after practice begin and before the first
 * poll. The same window generation then covers the leader-base atlas. */
int dotr_duel_window_media_enable_bases(dotr_duel_window_media_t *owner,
                                       unsigned bank, pvr_filter_mode_t filter,
                                       pvr_uv_clamp_t clamp);
/* Select banner text before the first poll. It shares the digit palette
 * and stays with the same render-retired window generation. */
int dotr_duel_window_media_enable_banner_font(dotr_duel_window_media_t *owner);
int dotr_duel_window_media_begin_deck(dotr_duel_window_media_t *owner, uint32_t medium);
#ifdef DOTR_SCENE_BANKS
/* Only the identical map/deck profile, between retirement and the first poll. */
void dotr_menu_windows_offer(dotr_duel_window_media_t *owner, uint32_t medium);
void dotr_menu_windows_take(dotr_duel_window_media_t *owner, uint32_t medium);
#endif
/* Window pair and Maple guide, no deck or lesson font. */
int dotr_duel_window_media_begin_map(dotr_duel_window_media_t *owner, uint32_t medium);
/* Select staged DUELFX before the first poll. Its two surfaces and palette
 * share the same named reader, staging allocation and render frame loan. */
int dotr_duel_window_media_enable_effects(dotr_duel_window_media_t *owner);
/* For draws using the clamped glow views. Admit only the shared palette
 * and defeat image from DUELFX; the full clash atlas stays unallocated. */
int dotr_duel_window_media_enable_compact_effects(dotr_duel_window_media_t *owner);
/* Select DUELCRS after DUELFX and before polling. Both files share the
 * same window frame generation, including the palette entries they use. */
int dotr_duel_window_media_enable_curse(dotr_duel_window_media_t *owner);
/* Select the baked C604 point-sampled numeral tile before polling. */
int dotr_duel_window_media_enable_numerals(dotr_duel_window_media_t *owner);
int dotr_duel_window_media_enable_sparks(dotr_duel_window_media_t *owner);
int dotr_duel_window_media_enable_glow(dotr_duel_window_media_t *owner);
int dotr_duel_window_media_enable_activation(dotr_duel_window_media_t *owner);
/* Select the clamped C500 particle atlas after DUELCRS and DUELGLOW. */
int dotr_duel_window_media_enable_bolts(dotr_duel_window_media_t *owner);
/* Select the common leader-hit and crush/status flame atlas. */
int dotr_duel_window_media_enable_hit(dotr_duel_window_media_t *owner);
int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify);
int dotr_duel_window_media_acquire(dotr_duel_window_media_t *owner, uint32_t medium,
                                   dotr_duel_window_view_t *view);
int dotr_duel_window_media_acquire_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         dotr_duel_panel_frame_t *frame);
/* Capture once at the game's window draw position and append both panels.
 * Returns 1 with a frame loan and snapshot when visible, or 0 when hidden.
 * Reuse that snapshot and loan for the later command guide and field label.
 * A refusal leaves the span extent, frame loan and snapshot unpublished. */
int dotr_duel_window_media_record_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         void *packets, size_t capacity, size_t *written,
                                         dotr_duel_panel_frame_t *frame,
                                         dotr_duel_player_panels_t *capture);
/* Call before issuing any sampled layer under exclusive ownership of
 * the chosen palette banks. Releases use the same windows
 * generation on owner->assets, after the frame's last render retirement. */
int dotr_duel_window_media_activate_panels(dotr_duel_window_media_t *owner,
                                          const dotr_duel_panel_frame_t *frame);
/* Existing frame loans still activate/release through owner->assets.
 * Removing this owner requires both file and render retirement. */
/* Call at the display-owned submit boundary after the preceding
 * render has retired and normal panel activation has succeeded. */
int dotr_duel_window_media_activate_effect_palette(dotr_duel_window_media_t *owner,
                                                    const dotr_duel_effect_palette_t *palette);
int dotr_duel_window_media_close(dotr_duel_window_media_t *owner);

#endif
