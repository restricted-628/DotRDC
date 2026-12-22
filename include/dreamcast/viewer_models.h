#ifndef DOTR_VIEWER_MODELS_H
#define DOTR_VIEWER_MODELS_H

#include "dreamcast/model_pose.h"

/* Mode 7, game thread only. Call after draining the outgoing renderer.
 * -ENOENT means no Compact recipe; no slots have been modified. Reserve
 * before legacy file admission. Publish roots in order 29, 34..38 only
 * after the matching two asset owners are ready. Retire on load failure
 * or after final render retirement, before SzDuel_Term3DView. */
enum { DOTR_VIEWER_VISIBLE = 6 };
int dotr_szmodel_viewer_supported(unsigned xax);
int dotr_szmodel_viewer_reserve(unsigned xax);
int dotr_szmodel_viewer_publish(unsigned xax, const float pivot[3],
                                const dotr_model_node_sphere_t *const roots[DOTR_VIEWER_VISIBLE],
                                const uint32_t nodes[DOTR_VIEWER_VISIBLE],
                                const uint32_t frames[DOTR_VIEWER_VISIBLE]);
int dotr_szmodel_viewer_retire(unsigned xax);

#endif
