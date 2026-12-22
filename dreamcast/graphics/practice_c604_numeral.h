#ifndef DOTR_PRACTICE_C604_NUMERAL_H
#define DOTR_PRACTICE_C604_NUMERAL_H

#include "dreamcast/c604_numeral.h"
#include "dreamcast/c604_glow.h"
#include "dreamcast/duel_card_draw.h"
#include "retained_field.h"
#include "duel_window_media.h"

typedef struct {
    const pvr_poly_hdr_t *material, *glow[DOTR_C604_QUAD_COUNT];
    uint8_t *quad_next, *quad_end;
    enum dotr_c604_glow_kind run;
    dotr_duel_effect_cards_t *cards;
    dotr_duel_effect_palette_t *effect_palette;
    dotr_field_packet_buffer_t *span;
    size_t original_bytes;
    float origin_x, origin_y;
    dotr_c604_numeral_t digits[5];
    unsigned count, quads[DOTR_C604_QUAD_COUNT];
    int error;
} dotr_practice_c604_numeral_t;

/* The practice window generation owns the immutable PAL4 image/palette.
 * Pass its live surface and keep the loan through final sampling. */
int dotr_practice_c604_numeral_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface);
/* Place the finished zero-key group in the source-ordered pass with the
 * other clash primitives. The origin maps GS pixels to physical PVR XY. */
int dotr_practice_c604_numeral_begin(dotr_practice_c604_numeral_t *capture,
                                     const pvr_poly_hdr_t *material, dotr_field_packet_buffer_t *span,
                                     float origin_x, float origin_y);
/* Bind the anchor to the current effect's ordered packet start. */
int dotr_practice_c604_capture_cards(dotr_practice_c604_numeral_t *capture,
                                     dotr_duel_effect_cards_t *cards);
int dotr_practice_c604_spark_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface);
int dotr_practice_c604_capture_sparks(dotr_practice_c604_numeral_t *capture,
                                      const pvr_poly_hdr_t *material);
void dotr_practice_glow_vertices(pvr_vertex_t vertices[4], enum dotr_c604_glow_kind kind,
                                  const dotr_c604_spark_t *quad, const float view_w[4],
                                  float origin_x, float origin_y);
int dotr_practice_c604_glow_bind(pvr_poly_hdr_t *out, enum dotr_c604_glow_kind kind,
                                 const pvr_txr_surface_t *surface);
int dotr_practice_glow_depth_spark_bind(pvr_poly_hdr_t *out, const pvr_txr_surface_t *surface);
int dotr_practice_c604_attach_glow(dotr_practice_c604_numeral_t *capture,
                                  enum dotr_c604_glow_kind kind, const pvr_poly_hdr_t *material);
int dotr_practice_c604_attach_slash_palette(dotr_practice_c604_numeral_t *capture,
                                           dotr_duel_effect_palette_t *palette);
int dotr_practice_c604_numeral_finish(dotr_practice_c604_numeral_t *capture, int invocation);

#endif
