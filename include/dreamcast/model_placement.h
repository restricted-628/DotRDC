#ifndef DOTR_MODEL_PLACEMENT_H
#define DOTR_MODEL_PLACEMENT_H

typedef struct {
    float position[3];
    int local_rotation[3], rotation[3];
    float scale[3];
    float pivot_offset[3], pivot_origin[3];
    float root_center[3], root_radius;
    int recenter;
} dotr_model_placement_t;

/* Capture the game-side inputs for the bound slot. Optional overrides
 * follow the game draw's additive position/rotation and multiplicative scale. */
int dotr_szmodel_capture_placement(int slot, dotr_model_placement_t *out,
                                   const float position[3], const int rotation[3],
                                   const float scale[3]);

/* Compose with the caller's selected view matrix. Exact parent/output
 * aliasing is supported. No current geometry or accelerator state is changed. */
void dotr_model_to_view(float out[16], const float parent[16],
                        const dotr_model_placement_t *placement);

#ifdef DOTR_DC_FUSED_TRS
/* Column vectors: parent * T * Rz * Ry * Rx * S. Optional inputs are
 * three 32-bit words each; rotation uses the low 16 bits per axis. */
void dotr_apply_trs(void *out, const void *parent, const void *scale,
                    const void *rotation, const void *translation);
#endif

#endif
