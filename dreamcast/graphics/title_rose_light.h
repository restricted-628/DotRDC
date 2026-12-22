#ifndef DOTR_TITLE_ROSE_LIGHT_H
#define DOTR_TITLE_ROSE_LIGHT_H

#include "title_rose_mesh.h"

/* Build all three strips before the caller opens an RTT scene. */
int dotr_rose_prepare_inner(const dotr_rose_pair_t *pair, unsigned side,
                            const dotr_title_rose_input_t *input,
                            const dotr_title_rose_camera_t *camera, dotr_rose_batch_t *batch);

#endif
