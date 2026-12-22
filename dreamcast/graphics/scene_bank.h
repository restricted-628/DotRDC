#ifndef DOTR_SCENE_BANK_H
#define DOTR_SCENE_BANK_H

#include <dc/pvr/pvr_txr.h>
#include <kos/ovl_bank.h>

typedef struct {
    const char *path;
    const ovl_bank_catalog_t *catalog;
    pvr_txr_surface_format_t format;
    unsigned count, palette_offset;
} dotr_scene_recipe_t;

extern const dotr_scene_recipe_t dotr_bank_title, dotr_bank_stone, dotr_bank_windows,
    dotr_bank_simon, dotr_bank_kaiba, dotr_bank_name, dotr_bank_tiles, dotr_bank_map_font;
#ifdef DOTR_DUEL_BANKS
extern const dotr_scene_recipe_t dotr_bank_curse, dotr_bank_numerals, dotr_bank_fan, dotr_bank_seals;
#endif

/* One zeroed, stationary writer per loading owner. The scene owns the
   surfaces even on failure. Never sample before success, or free before
   drain and retirement of the scene's own replay/render leases. */
typedef struct {
    ovl_bank_t *bank;
    const dotr_scene_recipe_t *recipe;
    pvr_txr_surface_t *surfaces;
} dotr_scene_writer_t;

int dotr_scene_bank_step(dotr_scene_writer_t *writer, const dotr_scene_recipe_t *recipe,
                         pvr_txr_surface_t *surfaces, unsigned count,
                         void *palette, size_t palette_bytes);
int dotr_scene_bank_drain(dotr_scene_writer_t *writer);
#endif
