#ifndef DOTR_VIEWER_SCENE_H
#define DOTR_VIEWER_SCENE_H

/* Synchronous placement callbacks. Position/rotation are borrowed only
 * during a call. The final slot 29 uses its own transform (both NULL).
 * A negative result stops the walk without visiting later placements. */
typedef struct {
    int (*model)(void *context, unsigned slot, const float position[4], const int rotation[4]);
    int (*fade)(void *context, const float position[4], unsigned alpha, float width, float depth);
    void *context;
} dotr_viewer_scene_sink_t;

/* No camera or game clock updates; safe to retry into an empty bank. */
int dotr_viewer_visit_scene(const dotr_viewer_scene_sink_t *sink);

/* Once per new viewer draw, before applying view 0. NULL denotes no
 * previously captured animated center. Does not walk a legacy model. */
int dotr_viewer_apply_camera(unsigned xax, const float pivot[3], const float *previous_y);

#endif
