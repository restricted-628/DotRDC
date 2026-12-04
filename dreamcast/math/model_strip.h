#ifndef DOTR_MODEL_STRIP_H
#define DOTR_MODEL_STRIP_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float lateral_scale;
    float near_z;
    float far_z;
} dotr_model_clip_t;

typedef struct {
    float height_slope;
    float height_offset;
    float depth_slope;
    float depth_offset;
} dotr_model_fog_t;

/* The clip values include the authored bias. Supply finite view XYZ and
 * projected W before division. Do not substitute pixel viewport limits. */
bool dotr_model_clip_reject(const dotr_model_clip_t *clip,
                            const float view_xyz[3], float projected_w);

/* Supply the three source flags in strip order. The submitter uses the
 * source corner index for winding and advances past suppressed triangles. */
bool dotr_model_strip_admitted(bool first, bool second, bool third);

/* Pass depth in view units, and the reconstructed world Y. Pair selection
 * belongs to the caller. The encoded fog byte uses 255 for full vertex color. */
uint8_t dotr_model_fog_byte(const dotr_model_fog_t *fog, float depth, float world_y);

#endif
