#ifndef DOTR_GRAPHICS_DUEL_BANNER_FONT_ASSET_H
#define DOTR_GRAPHICS_DUEL_BANNER_FONT_ASSET_H

#include "model_range.h"

enum {
    DOTR_DUEL_BANNER_FONT_WIDTH = 256,
    DOTR_DUEL_BANNER_FONT_HEIGHT = 256,
    DOTR_DUEL_BANNER_FONT_BYTES = DOTR_DUEL_BANNER_FONT_WIDTH * DOTR_DUEL_BANNER_FONT_HEIGHT / 2,
};

extern const dotr_model_extent_t dotr_duel_banner_font_extent;

#endif
