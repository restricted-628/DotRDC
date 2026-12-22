#ifndef DOTR_MODEL_PALETTE_H
#define DOTR_MODEL_PALETTE_H

#include "dreamcast/model_pose.h"
#include "model_vertex.h"

/* Prepare the caller's indexed joints from pose traversal records.
 * Joint 0 and unmapped slots remain untouched. Supply postprojection only
 * for normal, unclipped directional draws. For the static fast draw, the
 * input pose already contains projection. The arrays must be disjoint.
 * For point draws, copy the view-space normal columns to point_joint too. */
bool dotr_model_prepare_palette(dotr_model_joint_t *joint, dotr_model_point_joint_t *point_joint,
                                 size_t joint_count, const dotr_model_pose_t *pose,
                                 const dotr_model_pose_node_t *nodes, size_t count,
                                 const float rgb_from_view[3][3], const float *postprojection);

/* CPU alpha always receives the normal view-space pose and then composes
 * the raw GS projection on the left. Leave joint 0 and holes untouched.
 * Keep the two output rails separate when both palettes are live. */
bool dotr_model_prepare_alpha_palette(float (*positions)[16], size_t joint_count,
                                       const dotr_model_pose_t *pose,
                                       const dotr_model_pose_node_t *nodes, size_t count,
                                       const float view_to_screen[16]);

#endif
