#include "practice_meadow.h"
#include "practice_meadow_ranges.inc"
#include <errno.h>
#include <string.h>

_Static_assert(sizeof(dotr_meadow_vertex_t) == 20, "cooked rigid skin layout");
_Static_assert(offsetof(dotr_meadow_vertex_t, influence) == 4, "cooked influence offset");
_Static_assert(sizeof(meadow_extents) / sizeof(meadow_extents[0]) == DOTR_MEADOW_MEMBER_COUNT,
               "all meadow members must be bound");

int dotr_meadow_begin(dotr_model_reader_t *reader, enum dotr_meadow_member member,
                      void *storage, size_t bytes, dotr_model_verify_t verify, uint32_t *generation) {
    if ((unsigned)member >= DOTR_MEADOW_MEMBER_COUNT)
        return -EINVAL;
    return dotr_model_begin(reader, "DATA/MODEL.AFS", meadow_package_bytes,
                            &meadow_extents[member], storage, bytes, verify, generation);
}

int dotr_meadow_bind_pose(dotr_meadow_pose_t *out, const void *skin, size_t skin_bytes,
                          const void *materials, size_t material_bytes) {
    if (!out || !skin || !materials
        || skin_bytes != 89 * sizeof(dotr_meadow_vertex_t) || material_bytes != 4 * 48)
        return -EINVAL;
    /* The PC verifies the material/joint indices before sealing the digest.
     * The owner passes only the reader's verified, immutable generation. */
    for (unsigned i = 0; i < 4; ++i) {
        float row[12];
        memcpy(row, (const uint8_t *)materials + i * sizeof(row), sizeof(row));
        dotr_model_material_t *m = &out->material[i];
        memcpy(m->ambient, row, sizeof(m->ambient));
        memcpy(m->diffuse, row + 4, sizeof(m->diffuse));
        memcpy(m->ceiling, row + 8, sizeof(m->ceiling));
        m->alpha = row[7];
    }
    memcpy(out->skin, skin, sizeof(out->skin));
    return 0;
}

void dotr_meadow_project(const dotr_meadow_pose_t *pose, const dotr_model_nonpoint_t *method,
                         const dotr_model_joint_t joints[2],
                         dotr_model_vertex_t result[89], bool visible[89]) {
    for (unsigned i = 0; i < 89; ++i) {
        const dotr_meadow_vertex_t *v = &pose->skin[i];
        visible[i] = dotr_model_nonpoint_vertex(method, joints, 2, &v->influence, 1, false,
                                                &pose->material[v->material], &result[i]);
    }
}

void dotr_meadow_project_point(const dotr_meadow_pose_t *pose, const dotr_model_point_t *method,
                               const dotr_model_point_joint_t joints[2],
                               dotr_model_vertex_t result[89], bool visible[89]) {
    for (unsigned i = 0; i < 89; ++i) {
        const dotr_meadow_vertex_t *v = &pose->skin[i];
        visible[i] = dotr_model_point_vertex(method, joints, 2, &v->influence, 1, false,
                                             &pose->material[v->material], &result[i]);
    }
}
