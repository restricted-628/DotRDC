#ifndef DOTR_DREAMCAST_LOADING_H
#define DOTR_DREAMCAST_LOADING_H
#include "native_scene.h"
#include <stdbool.h>
#include <stdint.h>

/* Snapshot of the authored last layer. The 35-by-16 cell grid is split
 * into the new-page prefix followed by the previous page, when present. */
typedef struct {
    uint16_t prefix_cells;
    uint8_t page, previous_page, tile_alpha, label_rgba[4];
    bool draw_atlas, draw_previous;
} dotr_loading_layer_t;

/* Sample the loading artwork only from the draw owner, not asset probes. */
void dotr_game_loading_sync(uint32_t refresh);
/* Consume a tail step only after recording an admitted atlas layer.
 * Display replays and presentation retries only consume the saved bank. */
void dotr_game_loading_advance(void);
/* Snapshot the native loading layer without ticking it. A positive result
 * requires the verified loading atlas before recording this draw. */
int dotr_game_cold_loading(dotr_loading_layer_t *layer);
int dotr_native_loading_record(const dotr_loading_layer_t *layer);

/* Advance the private atlas writer from the outer game loop. Starting it
 * on the title lets the first loading draw bind only retired VRAM bytes. */
int dotr_loading_atlas_service(bool start);
/* Unlike scene-local listeners, this one spans the black mode switch. */
bool dotr_loading_media_epoch(uint32_t *epoch);
void dotr_native_loading_idle_wait(void);

typedef struct {
    dotr_loading_layer_t layer;
    unsigned fade_count;
    dotr_fade_color_t fades[2];
} dotr_loading_frame_t;
#endif
