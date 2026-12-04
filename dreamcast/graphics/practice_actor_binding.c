#include "practice_actor_binding.h"
#include "retained_skin.h"

#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct {
    float translation_factor;
    dotr_model_node_sphere_t spheres[];
} actor_bounds_t;

_Static_assert(sizeof(dotr_model_pose_node_t) == 44, "cooked skeleton ABI");
_Static_assert(offsetof(actor_bounds_t, spheres) == 4 && sizeof(dotr_model_node_sphere_t) == 16,
               "cooked actor bounds ABI");
_Static_assert(offsetof(dotr_packed_skin_row_t, influences) == 4 && sizeof(dotr_model_influence_t) == 16 &&
               offsetof(dotr_model_influence_t, normal) == 4 && offsetof(dotr_model_influence_t, xyz) == 10,
               "cooked MONSTER skin ABI");

int dotr_practice_actor_bind(dotr_practice_actor_binding_t *out,
                              const dotr_practice_actor_source_t *source,
                              const dotr_model_material_t *materials, size_t material_count) {
    if(!out || !source || !materials || !material_count ||
       !source->skeleton || !source->skin || !source->bounds || !source->node_count || !source->sample_count ||
       (((uintptr_t)source->skeleton | (uintptr_t)source->bounds) & 3u) ||
       ((uintptr_t)source->skin & 1u))
        return -EINVAL;
    if(source->skeleton_bytes % sizeof(dotr_model_pose_node_t) ||
       source->skeleton_bytes / sizeof(dotr_model_pose_node_t) != source->node_count ||
       source->bounds_bytes < sizeof(actor_bounds_t) ||
       (source->bounds_bytes - sizeof(actor_bounds_t)) % sizeof(dotr_model_node_sphere_t) ||
       (source->bounds_bytes - sizeof(actor_bounds_t)) / sizeof(dotr_model_node_sphere_t) != source->node_count)
        return -EBADMSG;

    const actor_bounds_t *bounds = source->bounds;
    if(!isfinite(bounds->translation_factor) || bounds->translation_factor <= 0 ||
       bounds->spheres[0].radius <= 0)
        return -EBADMSG;

    const dotr_model_pose_node_t *nodes = source->skeleton;
    size_t joint_count = 0;
    for(size_t n = 0; n < source->node_count; ++n) {
        const dotr_model_pose_node_t *node = &nodes[n];
        if(node->parent < -1 || (node->parent >= 0 && (size_t)node->parent >= n))
            return -EBADMSG;
        const dotr_model_node_sphere_t *sphere = &bounds->spheres[n];
        if(!isfinite(sphere->radius) || sphere->radius < 0 ||
           !isfinite(sphere->center[0]) || !isfinite(sphere->center[1]) || !isfinite(sphere->center[2]))
            return -EBADMSG;
        if(node->joint && node->joint >= joint_count)
            joint_count = (size_t)node->joint + 1;
    }
    if(!joint_count)
        return -EBADMSG;

    /* Source joint IDs are 16 bit. The manifest limits this admission
     * scratch to the skeleton's actual palette, with an 8 KiB ABI ceiling. */
    uint32_t exported[(joint_count + 31) / 32];
    memset(exported, 0, sizeof(exported));
    for(size_t n = 0; n < source->node_count; ++n) {
        const unsigned joint = nodes[n].joint;
        if(!joint)
            continue;
        const uint32_t flag = UINT32_C(1) << (joint & 31);
        if(exported[joint >> 5] & flag)
            return -EBADMSG;
        exported[joint >> 5] |= flag;
    }

    const uint8_t *cursor = source->skin;
    size_t left = source->skin_bytes;
    for(size_t n = 0; n < source->sample_count; ++n) {
        if(left < sizeof(dotr_packed_skin_row_t))
            return -EBADMSG;
        const dotr_packed_skin_row_t *row = (const void *)cursor;
        if(row->material >= material_count || !row->count ||
           row->count > (left - sizeof(*row)) / sizeof(*row->influences))
            return -EBADMSG;
        bool has_weight = false;
        for(unsigned i = 0; i < row->count; ++i) {
            const unsigned joint = row->influences[i].joint;
            if(joint >= joint_count || !(exported[joint >> 5] & (UINT32_C(1) << (joint & 31))))
                return -EBADMSG;
            has_weight |= row->influences[i].weight != 0;
        }
        if(!has_weight)
            return -EBADMSG;
        const size_t bytes = dotr_packed_skin_row_bytes(row);
        cursor += bytes;
        left -= bytes;
    }
    if(left)
        return -EBADMSG;

    *out = (dotr_practice_actor_binding_t){
        .topology = {
            .model = {
                .nodes = nodes, .node_count = source->node_count, .joint_count = joint_count,
                .sample_count = source->sample_count,
            },
            .skin = source->skin, .materials = materials,
        },
        .spheres = bounds->spheres, .translation_factor = bounds->translation_factor,
    };
    return 0;
}
