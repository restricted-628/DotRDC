#ifdef DOTR_DREAMCAST
#if defined(__sh__) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os", "fp-contract=off")
#endif
#include "dreamcast/model_material.h"

_Static_assert(sizeof(dotr_model_material_record_t) == 48, "material record");

static float saturate(float value)
{
    if (value < 0.0f)
        return 0.0f;
    return value <= 255.0f ? value : 255.0f;
}

void dotr_model_adjust_material(dotr_model_material_record_t *material,
                                const dotr_model_material_control_t *control)
{
    if (control->replace) {
        const int diffuse = material->diffuse[0] != 0.0f;
        for (int ch = 0; ch < 3; ++ch) {
            material->ambient[ch] = control->color[ch];
            if (diffuse)
                material->diffuse[ch] = control->color[ch];
            material->ceiling[ch] = control->color[ch];
        }
        material->alpha = control->color[3];
    }
    if (control->add) {
        const int diffuse = material->diffuse[0] != 0.0f;
        for (int ch = 0; ch < 3; ++ch) {
            material->ambient[ch] = saturate(material->ambient[ch] + control->color[ch]);
            if (diffuse)
                material->diffuse[ch] += control->color[ch];
            material->diffuse[ch] = saturate(material->diffuse[ch]);
            material->ceiling[ch] = saturate(material->ceiling[ch] + control->color[ch]);
        }
        material->alpha = saturate(material->alpha + control->color[3]);
    }
    if (control->scale && material->diffuse[0] != 0.0f)
        for (int ch = 0; ch < 3; ++ch) {
            material->ambient[ch] *= control->ambient_gain;
            material->diffuse[ch] *= control->diffuse_gain;
            material->ceiling[ch] *= control->ceiling_gain;
        }
}
#endif
