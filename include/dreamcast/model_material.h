#ifndef DOTR_MODEL_MATERIAL_H
#define DOTR_MODEL_MATERIAL_H

/* The authored material is three four-word rows. The first and last W
 * fields retain their source bits through model intensity changes. */
typedef struct {
    float ambient[3], ambient_w;
    float diffuse[3], alpha;
    float ceiling[3], ceiling_w;
} dotr_model_material_record_t;

typedef struct {
    int replace, add, scale;
    float color[4];
    float diffuse_gain, ambient_gain, ceiling_gain;
} dotr_model_material_control_t;

void dotr_model_adjust_material(dotr_model_material_record_t *material,
                                const dotr_model_material_control_t *control);

#endif
