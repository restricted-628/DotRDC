#include "practice_normal_binding.h"

#include <errno.h>
#include <string.h>

int dotr_practice_normal_prepare(dotr_practice_normal_binding_t *out,
                                 const dotr_practice_model_asset_t *model,
                                 const pvr_poly_cxt_t *base) {
    if(!out || !model || model->slot != 81 || model->node_count != 1 || !base)
        return -EINVAL;
    dotr_practice_normal_binding_t candidate;
    const size_t strip_count = sizeof(candidate.materials) / sizeof(candidate.materials[0]);
    if(model->geometry->cache.strip_count != strip_count || model->motion[0].frames ||
       !model->root || model->skeleton->parent != -1 || model->skeleton->joint != 1)
        return -ENOTSUP;

    int status = dotr_meadow_bind_pose(&candidate.pose, model->skin.data, model->skin.bytes,
                                      model->materials.data, model->materials.bytes);
    if(status < 0)
        return status;
    const size_t samples = sizeof(candidate.pose.skin) / sizeof(candidate.pose.skin[0]);
    status = dotr_retained_field_bind(&candidate.mesh, model->geometry, samples);
    if(status < 0)
        return status;

    for(unsigned i = 0; i < strip_count; ++i) {
        pvr_material_t material;
        status = dotr_practice_compile_material(&material, model, i, base);
        if(status < 0)
            return status;
        if(material.list != PVR_LIST_OP_POLY ||
           (i && memcmp(&candidate.header, &material.header, sizeof(candidate.header))))
            return -ENOTSUP;
        if(!i)
            candidate.header = material.header;
    }
    candidate.source = (dotr_retained_draw_source_t){0};
    memcpy(candidate.source.root_center, model->root->center, sizeof(candidate.source.root_center));
    candidate.root = model->skeleton;
    for(unsigned i = 0; i < strip_count; ++i)
        candidate.materials[i] = &out->header;
    *out = candidate;
    return 0;
}

dotr_normal_field_draw_t dotr_practice_normal_draw(const dotr_practice_normal_binding_t *binding) {
    return (dotr_normal_field_draw_t){&binding->mesh, &binding->pose, binding->root,
                                      binding->materials, &binding->source};
}
