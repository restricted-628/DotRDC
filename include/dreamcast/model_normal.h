#ifndef DOTR_MODEL_NORMAL_H
#define DOTR_MODEL_NORMAL_H

/* Three output normal columns have a four-lane stride. This is the
 * authored root normal basis before applying the model's joint rotations.
 * The output and current position matrix use disjoint storage. */
void dotr_model_root_normal_basis(float *out, const float *position);

#endif
