#ifndef DOTR_CAMPAIGN_STONE_ENTRY_H
#define DOTR_CAMPAIGN_STONE_ENTRY_H

#include "campaign_stone_scene.h"
#ifdef DOTR_SCENE_BANKS
#include "scene_bank.h"
#endif
#include "campaign_sparks.h"
#include "campaign_ribbon.h"
#include "campaign_face_draw.h"
#include "vram_read.h"
#include "dreamcast/campaign_opening_mode.h"

typedef struct {
    dotr_model_reader_t reader;
    dotr_vram_read_t direct;
#ifdef DOTR_SCENE_BANKS
    dotr_scene_writer_t writer;
#endif
    dotr_campaign_sparks_t sparks;
    dotr_campaign_ribbon_t ribbon;
    pvr_txr_surface_t faces[2];
    dotr_campaign_face_binding_t face_bindings[2];
    void *scratch;
    dotr_model_verify_t verify;
    uint32_t generation;
    unsigned member, spark_bank, ribbon_bank;
    bool enabled, acquired, cancelled, effect_texels_ready;
} dotr_campaign_opening_media_t;

typedef struct {
    dotr_campaign_stone_scene_t scene;
    dotr_campaign_opening_media_t media;
    int failure;
    bool requested, published, closing;
} dotr_campaign_stone_entry_t;

/* The installed configuration and callback remain live through mode close.
 * The scene renderer supplies the active medium and owns the supplied
 * scratch and palette with the same retirement rules as a prepared frame. */
typedef struct dotr_campaign_stone_mode {
    dotr_campaign_stone_entry_t *entry;
    uint32_t (*medium)(void *context);
    void *context, *scratch;
    size_t capacity;
    unsigned palette, spark_palette, ribbon_palette;
    dotr_model_verify_t verify;
    int (*prepare_ui)(void *context, uint32_t medium);
} dotr_campaign_stone_mode_t;

/* Called instead of the raw group read at TkCamp_Init(0). Claim one
 * mode-11 entry, including terminal failures. Use the authored loading
 * phase while the native asset owner or game queue is still pending. */
int dotr_campaign_stone_entry_begin(dotr_campaign_stone_entry_t *entry, uint32_t medium,
    unsigned palette, void *scratch, size_t capacity, dotr_model_verify_t verify);
int dotr_campaign_stone_entry_poll(dotr_campaign_stone_entry_t *entry, uint32_t medium);

typedef struct {
    dotr_campaign_stone_scene_view_t stone;
    const dotr_campaign_sparks_t *sparks;
    const dotr_campaign_ribbon_t *ribbon;
    const dotr_campaign_face_binding_t *faces;
} dotr_campaign_opening_view_t;

/* One lease for the complete opening sample set. The display holds it
 * while a bank is replayable and until its exact last render COMPLETE. */
int dotr_campaign_stone_entry_acquire(dotr_campaign_stone_entry_t *entry, uint32_t medium,
                                      dotr_campaign_opening_view_t *out);
int dotr_campaign_stone_entry_activate(const dotr_campaign_stone_entry_t *entry, uint32_t lease);
int dotr_campaign_stone_entry_release(dotr_campaign_stone_entry_t *entry, uint32_t lease);

/* Hide the game slot state before dropping the assets. A render loan keeps
 * the already recorded bank's immutable geometry and textures alive. */
int dotr_campaign_stone_entry_close(dotr_campaign_stone_entry_t *entry);

#endif
