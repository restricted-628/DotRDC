#include "practice_actor_binding.h"
#include "retained_skin.h"

#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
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
    if(bounds->translation_factor <= 0 ||
       bounds->spheres[0].radius <= 0)
        return -EBADMSG;

    const dotr_model_pose_node_t *nodes = source->skeleton;
    size_t joint_count = 0;
    for(size_t n = 0; n < source->node_count; ++n) {
        const dotr_model_pose_node_t *node = &nodes[n];
        if(node->parent < -1 || (node->parent >= 0 && (size_t)node->parent >= n))
            return -EBADMSG;
        const dotr_model_node_sphere_t *sphere = &bounds->spheres[n];
        if(sphere->radius < 0)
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

int dotr_practice_actor_compact_joints(retained_packed_model_t *packed,
                                       void *skeleton, void *skin) {
    if(!packed || !skeleton || !skin || packed->model.nodes != skeleton ||
       packed->skin != skin || packed->runs)
        return -EINVAL;
    /* The verified binding guarantees each influence names an exported
       joint. Keep numeric order so grouping and evaluation are unchanged. */
    const size_t count = packed->model.joint_count;
    if(!count || count > UINT16_MAX + 1u)
        return -EINVAL;
    uint16_t *map = calloc(count, sizeof(*map));
    if(!map)
        return -ENOMEM;
    dotr_model_pose_node_t *nodes = skeleton;
    for(size_t i = 0; i < packed->model.node_count; ++i)
        map[nodes[i].joint] = 1;
    map[0] = 0;
    size_t next = 1;
    for(size_t i = 1; i < count; ++i)
        if(map[i])
            map[i] = next++;
    for(size_t i = 0; i < packed->model.node_count; ++i)
        nodes[i].joint = map[nodes[i].joint];
    uint8_t *cursor = skin;
    for(size_t i = 0; i < packed->model.sample_count; ++i) {
        dotr_packed_skin_row_t *row = (void *)cursor;
        for(size_t j = 0; j < row->count; ++j)
            row->influences[j].joint = map[row->influences[j].joint];
        cursor += dotr_packed_skin_row_bytes(row);
    }
    packed->model.joint_count = next;
    free(map);
    return 0;
}

#ifdef DOTR_COMPACT_JOINT_SPANS
#include <dc/pvr_chunk_work.h>
#endif

/* MONSTER uses variable joint-local XYZ and 12-bit fractional weights,
 * not Skin4. Only an exact unit influence can join a rigid work group.
 * Bound temporary space independently of the vertex count. */
enum { WORK_BATCH = 64 };
typedef struct {
    size_t *next;
    size_t weighted, total;
    retained_skin_run_t *runs;
#ifdef DOTR_COMPACT_JOINT_SPANS
    pvr_chunk_vertex_work_t keys[WORK_BATCH];
    uint16_t offsets[WORK_BATCH];
#endif
} actor_schedule_t;

#ifdef DOTR_COMPACT_JOINT_SPANS
static int skin_span(void *context, uint32_t group,
                     const pvr_chunk_vertex_work_t *vertices, size_t count) {
    actor_schedule_t *s = context;
    size_t bucket = group == PVR_CHUNK_WORK_WEIGHTED ? s->weighted : group;
    size_t at = s->next[bucket]++;
    if(s->runs)
        s->runs[at] = (retained_skin_run_t){
            s->offsets[vertices - s->keys], vertices->index, (uint16_t)count
        };
    else
        ++s->total;
    return 0;
}

static int visit_skin(const retained_packed_model_t *packed, actor_schedule_t *s) {
    const uint8_t *base = packed->skin, *cursor = base;
    for(size_t i = 0; i < packed->model.sample_count;) {
        size_t n = 0;
        while(n < WORK_BATCH && i < packed->model.sample_count) {
            const dotr_packed_skin_row_t *row = (const void *)cursor;
            const size_t offset = (size_t)(cursor - base) / sizeof(uint32_t);
            if(offset > UINT16_MAX)
                return -EOVERFLOW;
            s->offsets[n] = (uint16_t)offset;
            s->keys[n++] = (pvr_chunk_vertex_work_t){
                dotr_packed_skin_uses_weights(row) ? PVR_CHUNK_WORK_WEIGHTED : row->influences[0].joint,
                (uint16_t)i++
            };
            cursor += dotr_packed_skin_row_bytes(row);
        }
        if(pvr_chunk_vertex_work_visit(s->keys, n, skin_span, s))
            return -1;
    }
    return 0;
}
#else
/* Older SDK snapshots lack the generic work visitor. Walk the variable
 * records directly and group adjacent samples, retaining their destination
 * indices. A weighted row stays intact, including the influence order. */
static int visit_skin(const retained_packed_model_t *packed, actor_schedule_t *s) {
    const uint8_t *base = packed->skin, *cursor = base;
    size_t previous = SIZE_MAX, at = 0;
    for(size_t i = 0; i < packed->model.sample_count; ++i) {
        const dotr_packed_skin_row_t *row = (const void *)cursor;
        size_t key = dotr_packed_skin_uses_weights(row) ? s->weighted : row->influences[0].joint;
        if(key != previous || i == UINT16_MAX) {
            const size_t offset = (size_t)(cursor - base) / sizeof(uint32_t);
            if(offset > UINT16_MAX)
                return -EOVERFLOW;
            at = s->next[key]++;
            if(s->runs)
                s->runs[at] = (retained_skin_run_t){(uint16_t)offset, (uint16_t)i, 1};
            else
                ++s->total;
            previous = key;
        } else if(s->runs)
            ++s->runs[at].count;
        cursor += dotr_packed_skin_row_bytes(row);
    }
    return 0;
}
#endif

retained_skin_run_t *dotr_practice_actor_schedule(retained_packed_model_t *packed) {
    if(packed->runs || packed->model.sample_count > UINT16_MAX + 1u)
        return NULL;
    actor_schedule_t s = {.weighted = packed->model.joint_count};
    s.next = calloc(s.weighted + 1, sizeof(*s.next));
    if(!s.next)
        return NULL;
    if(!visit_skin(packed, &s)) {
        /* Stable counting sort on spans, not on individual influences. */
        size_t offset = 0, groups = 0;
        for(size_t j = 0; j <= s.weighted; ++j) {
            size_t count = s.next[j];
            groups += count != 0;
            s.next[j] = offset;
            offset += count;
        }
        /* Skip already contiguous streams and cap the optional per-mesh
         * schedule at 8 KiB. No frame allocation or per-vertex index map. */
        if(groups > 1 && groups < s.total && s.total <= 8192 / sizeof(*s.runs)) {
            s.runs = malloc(s.total * sizeof(*s.runs));
            if(s.runs && !visit_skin(packed, &s)) {
                packed->runs = s.runs;
                packed->run_count = s.total;
            } else {
                free(s.runs);
                s.runs = NULL;
            }
        }
    }
    free(s.next);
    return s.runs;
}
