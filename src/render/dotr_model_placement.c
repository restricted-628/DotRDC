#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/matrix_math.h"
#include "dreamcast/model_placement.h"

extern void RhGeom_GetRotXYZMatrix(void *out, void *angles);
extern void RhGeom_GetScaleRotXYZTransMatrix(void *out, void *scale, void *rotation,
                                             void *position);
extern void RhGeom_GetTransMatrix(void *out, float *position);

void dotr_model_to_view(float out[16], const float parent[16],
                        const dotr_model_placement_t *placement)
{
    float current[16], local[16], columns[12];
    const float translation[4] = {
        placement->position[0], placement->position[1], placement->position[2], 1.0f
    };
    __builtin_memcpy(current, parent, sizeof(current));
    dotr_transform(parent, translation, current + 12);
    RhGeom_GetRotXYZMatrix(local, (void *)placement->local_rotation);
    for (int i = 0; i < 3; ++i)
        dotr_transform(current, local + 4*i, columns + 4*i);
    __builtin_memcpy(current, columns, sizeof(columns));

    RhGeom_GetScaleRotXYZTransMatrix(local, (void *)placement->scale,
                                    (void *)placement->rotation,
                                    placement->recenter ? (void *)placement->pivot_offset : 0);
    dotr_multiply(out, current, local);
    if (placement->recenter) {
        RhGeom_GetTransMatrix(local, (float *)placement->pivot_origin);
        dotr_multiply(out, out, local);
    }
}
#endif
