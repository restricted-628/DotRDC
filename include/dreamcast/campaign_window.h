#ifndef DOTR_CAMPAIGN_WINDOW_H
#define DOTR_CAMPAIGN_WINDOW_H

#include <stdbool.h>
#include <stdint.h>
enum { DOTR_CAMPAIGN_UI_VMU = 0xfe, DOTR_CAMPAIGN_UI_SOLID = 0xff };

typedef struct {
    int16_t x, y;
    uint16_t u, v; /* 12.4 source texel coordinates */
    uint8_t r, g, b, a; /* source modulation weights */
} dotr_campaign_ui_corner_t;

typedef struct {
    dotr_campaign_ui_corner_t corners[4];
    uint32_t depth;
    uint8_t texture; /* campaign atlas number, standalone VMU or solid */
} dotr_campaign_ui_quad_t;

typedef struct {
    int (*emit)(void *user, const dotr_campaign_ui_quad_t *quad);
    void *user;
} dotr_campaign_ui_sink_t;

typedef struct {
    int16_t x0, y0, x1, y1, kind;
} dotr_campaign_window_rect_t;

/* Emit the authored rectangle decomposition directly to the native scene.
 * Native callers use source atlas slots 0 and 1, assigned in Taku_Camp_2D. */
int dotr_campaign_window_emit(const dotr_campaign_ui_sink_t *sink, const dotr_campaign_window_rect_t *rect,
                              unsigned style, int x, int y, unsigned alpha);

/* Opening speaker chrome uses these original object/FT4 table records
 * and the same window writer with its authored depth offset. */
int dotr_campaign_window_emit_depth(const dotr_campaign_ui_sink_t *sink,
    const dotr_campaign_window_rect_t *rect, unsigned style, int x, int y,
    unsigned alpha, unsigned depth);
int dotr_campaign_ui_object(const dotr_campaign_ui_sink_t *sink, const void *object, int dx, int dy);
int dotr_campaign_ui_ft4(const dotr_campaign_ui_sink_t *sink, const void *object,
                         int dx, int dy, bool flip_v);

#endif
