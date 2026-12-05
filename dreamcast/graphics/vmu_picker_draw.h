#ifndef DOTR_VMU_PICKER_DRAW_H
#define DOTR_VMU_PICKER_DRAW_H

#include <dc/pvr.h>
#include "vmu_picker_layout.h"
#include "card_frame.h"

enum {
    DOTR_VMU_PICKER_GLYPHS = 224, DOTR_VMU_PICKER_ICON_BYTES = 2048,
    DOTR_VMU_PICKER_FRAME_BYTES = DOTR_VMU_PICKER_FRAMES * 12 *
                                  (sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t))
};

typedef struct {
    pvr_poly_hdr_t solid;
    _Alignas(32) unsigned char frame_commands[DOTR_VMU_PICKER_FRAME_BYTES];
    size_t frame_bytes;
    pvr_sprite_hdr_t font, vmu;
    pvr_vertex_t panels[DOTR_VMU_PICKER_RECTS * 4];
    pvr_sprite_txr_t glyphs[DOTR_VMU_PICKER_GLYPHS];
    pvr_sprite_txr_t icons[DOTR_VMU_PICKER_MAX_ROWS];
    unsigned panel_count, glyph_count, icon_count;
} dotr_vmu_picker_draw_t;

extern const uint32_t dotr_vmu_picker_palette[16];

/* The owner supplies a compiled DotR card frame, the PAL4 font and its
 * palette, and the ARGB1555 VMU texture. Keep all surfaces and the palette
 * live until the final sampling render reaches COMPLETE. */
int dotr_vmu_picker_prepare(dotr_vmu_picker_draw_t *draw,
                             const dotr_vmu_picker_layout_t *layout,
                             pvr_ptr_t texture, unsigned bank, pvr_ptr_t vmu, const dotr_card_frame_t *frame);
/* Issue cached commands in an already-open ordered translucent list. */
int dotr_vmu_picker_submit(const dotr_vmu_picker_draw_t *draw);

#endif
