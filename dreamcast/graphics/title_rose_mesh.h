#ifndef DOTR_TITLE_ROSE_MESH_H
#define DOTR_TITLE_ROSE_MESH_H

#include <dc/pvr.h>
#include "dreamcast/title_rose.h"

typedef struct {
    uint8_t index, end;
    float u, v;
} dotr_rose_corner_t;
typedef struct {
    float xyz[6][3], normal[6][3], material[12];
    dotr_rose_corner_t corners[14];
} dotr_rose_mesh_t;
typedef struct {
    dotr_rose_mesh_t mesh[2];
    uint16_t angle[201];
    bool ready;
} dotr_rose_pair_t;

typedef struct {
    float xyz[3], normal[3];
} dotr_rose_point_t;

/* Admit the authenticated geometry lease once. All referenced values are
 * copied before success, so this object can outlive the Storage lease. */
int dotr_rose_pair_open(dotr_rose_pair_t *pair, const void *geometry, size_t bytes);
/* Return six independently addressable world points and rotated source normals.
 * Refuse non-uniform model scale until normal transformation is qualified. */
int dotr_rose_pose(const dotr_rose_pair_t *pair, unsigned side,
                   const dotr_title_rose_input_t *input, dotr_rose_point_t points[6]);
/* Prepare the original 640x448 model layer. Colors are computed by its lighting
 * owner, before the menu fade. Output is three strips for the caller's RTT. */
int dotr_rose_vertices(const dotr_rose_pair_t *pair, unsigned side,
                       const dotr_title_rose_camera_t *camera,
                       const dotr_rose_point_t points[6], const uint32_t colors[6],
                       pvr_vertex_t output[14]);

/* Both model slots share one immutable texture and material in the ordered RTT
 * list. The display owner pins it across the render ticket. */
typedef struct {
    pvr_poly_hdr_t header;
    pvr_vertex_t vertices[14];
} dotr_rose_batch_t;
int dotr_rose_bind(dotr_rose_batch_t *batch, const pvr_txr_surface_t *texture);
int dotr_rose_submit(const dotr_rose_batch_t *batch);

#endif
