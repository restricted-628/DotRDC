#ifndef DOTR_GAME_DUEL_FIELD_PREVIEW_H
#define DOTR_GAME_DUEL_FIELD_PREVIEW_H

#include "dreamcast/duel_player_panels.h"

typedef int (*dotr_duel_preview_record_t)(unsigned slot, const int rotation[3],
                                         uint32_t background, void *context);

/* Reproduce the source preview's temporary view and intensity for one
 * logical HUD frame. The callback records CPU commands only.
 * Returns the callback result, or zero if the piece is hidden. */
int dotr_duel_capture_field_preview(const dotr_duel_player_panels_t *hud,
                                    dotr_duel_preview_record_t record, void *context);

#endif
