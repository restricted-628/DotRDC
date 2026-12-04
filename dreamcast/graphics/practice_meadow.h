#ifndef DOTR_PRACTICE_MEADOW_H
#define DOTR_PRACTICE_MEADOW_H

#include "model_range.h"
#include "model_vertex.h"


enum dotr_meadow_member {
    DOTR_MEADOW_CACHE, DOTR_MEADOW_SKIN, DOTR_MEADOW_MATERIAL,
    DOTR_MEADOW_SKELETON, DOTR_MEADOW_SURFACE, DOTR_MEADOW_MEMBER_COUNT
};

/* Begin a verified exact sector read. The Storage reader owns the destination
 * until its matching generation is acquired and released, or discarded. */
int dotr_meadow_begin(dotr_model_reader_t *reader, enum dotr_meadow_member member,
                      void *storage, size_t bytes, dotr_model_verify_t verify, uint32_t *generation);

/* The enrolled asset has one influence per source index. These records come
 * from the verified CPU skin member. Materials are prepared once on admission. */
typedef struct {
    uint16_t material, count;
    dotr_model_influence_t influence;
} dotr_meadow_vertex_t;

typedef struct {
    dotr_meadow_vertex_t skin[89];
    dotr_model_material_t material[4];
} dotr_meadow_pose_t;

/* Both verified byte ranges may retire on return. */
int dotr_meadow_bind_pose(dotr_meadow_pose_t *out, const void *skin, size_t skin_bytes,
                          const void *materials, size_t material_bytes);

/* Project and shade each distinct source vertex once. One joint is published
 * at index 1 by the authored root. Keep rejected corners out of strip assembly.
 * The output holds source screen XY and reciprocal W, original RGBA and fog. */
void dotr_meadow_project(const dotr_meadow_pose_t *pose, const dotr_model_nonpoint_t *method,
                         const dotr_model_joint_t joints[2],
                         dotr_model_vertex_t result[89], bool visible[89]);
void dotr_meadow_project_point(const dotr_meadow_pose_t *pose, const dotr_model_point_t *method,
                               const dotr_model_point_joint_t joints[2],
                               dotr_model_vertex_t result[89], bool visible[89]);

#endif
