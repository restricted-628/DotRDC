#ifndef DOTR_MODEL_VOLUME_H
#define DOTR_MODEL_VOLUME_H

enum {
    DOTR_MODEL_VOLUME_VISIBLE = 1,
    DOTR_MODEL_VOLUME_VIEWPORT = 2,
    DOTR_MODEL_VOLUME_GUARD = 4,
};

typedef enum {
    DOTR_MODEL_CULLED,
    DOTR_MODEL_FAST,
    DOTR_MODEL_NORMAL,
} dotr_model_route_t;

typedef struct {
    float near_depth, far_depth;
    float focal_distance, width_over_aspect, height_over_aspect;
    float guard_plane_squared, width_plane_squared, height_plane_squared;
} dotr_model_volume_t;

/* Capture from the current game view after its view parameters are set. */
int dotr_rhview_model_volume(dotr_model_volume_t *out);

/* The model draw's authored sphere flags. This is the view-space guard
 * used for its method choice. A tighter output viewport can cull independently. */
int dotr_model_volume_sphere(const dotr_model_volume_t *volume, const float view_center[3],
                             float radius);

/* Use the authored static draw selection after the root sphere and light
 * range checks. Animated draws obtain their guard flags from posed nodes. */
dotr_model_route_t dotr_model_volume_route(int volume_flags, int has_alpha, int point_in_range);

#endif
