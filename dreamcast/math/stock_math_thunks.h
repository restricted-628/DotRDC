#ifndef DOTR_STOCK_MATH_THUNKS_H
#define DOTR_STOCK_MATH_THUNKS_H

/* Stable resident entry points for the original typed member imports. */
void dotr_stock_c400_apply_matrix(void *out, void *matrix, void *src);
int dotr_stock_c401_project_quad(void *src, void *work, void *matrix,
                                 void *packet, float *average);

#endif
