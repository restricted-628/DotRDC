#ifndef DOTR_BATTLE_FEEDBACK_H
#define DOTR_BATTLE_FEEDBACK_H
#include <dc/pvr.h>

/* A frame bank owns the image through the main render's read retirement.
 * The producer ticket is independent; a failed submission without a
 * matching ticket must retain its target. */
typedef struct {
    pvr_txr_surface_t image;
    pvr_render_ticket_t writer;
    int error;
    bool started;
} dotr_battle_feedback_t;

int dotr_battle_feedback_prepare(dotr_battle_feedback_t *f, const pvr_render_ticket_t *previous);
int dotr_battle_feedback_retire(dotr_battle_feedback_t *f);
/* Use the same displayed-page copy for the campaign Save backdrop. */
int dotr_save_map_capture(dotr_battle_feedback_t *map);
int dotr_battle_feedback_bind(dotr_battle_feedback_t *f);

/* Synchronous capture only. The frame holds the target, not this callback. */
typedef struct {
    const pvr_txr_surface_t *image;
    int x,y;
    unsigned width,height;
    const pvr_txr_surface_t *mask;
    void *post;
    size_t post_capacity, *post_bytes;
    unsigned shift_x, shift_y;
    int (*prepare_mask)(void *,const pvr_txr_surface_t **);
} dotr_battle_crop_t;
typedef int (*dotr_battle_capture_fn)(void *,int,unsigned,dotr_battle_crop_t *);
int dotr_battle_shot_bind(dotr_battle_capture_fn capture,void *context);
#endif
