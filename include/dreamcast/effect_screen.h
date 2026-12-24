#ifndef DOTR_EFFECT_SCREEN_H
#define DOTR_EFFECT_SCREEN_H

/* Retain camera-space W for authored ordering. No 12.4 conversion or
 * packed depth store for a screen-only draw. Outputs untouched on clip. */
int dotr_effect_project_xy(const void *point, const void *view, float *x, float *y, float *w);

/* Preserve the inclusive final sixteenth of the particle window. */
static inline int dotr_effect_visible(float x, float y) {
    return x >= 1408.f && x < 2688.0625f && y >= 1600.f && y < 2496.0625f;
}

#endif
