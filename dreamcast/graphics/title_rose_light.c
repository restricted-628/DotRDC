#include "title_rose_light.h"
#include <errno.h>

/* GS modulation and alpha use 128 for unity; PVR uses 255. */
static unsigned multiplier(unsigned gs) {
    return (gs*255+64)>>7;
}

/* The admitted cold title view has no directional, point or fog program. */
static int material_color(const dotr_rose_mesh_t *mesh, const dotr_title_rose_input_t *s,
                          uint32_t *out) {
    const float *mat = mesh->material;
    if ((s->blend_modes & 3) || ((s->blend_modes & 12) && s->overlay_alpha) ||
        s->rgba[0]!=128 || s->rgba[1]!=128 || s->rgba[2]!=128 || s->rgba[3]!=128)
        return -ENOTSUP;
    if (!(mat[7]>=0 && mat[7]<=128)) return -ERANGE;
    unsigned alpha = (unsigned)mat[7];
    uint32_t color = multiplier(alpha)<<24;
    for (unsigned ch=0; ch<3; ++ch) {
        float level = mat[ch]*s->light_gain[1];
        if (level>mat[8+ch]) level=mat[8+ch];
        if (!(level>=0 && level<129)) return -ENOTSUP;
        unsigned gs=(unsigned)level;
        /* Minimum source blue is 9/31. Leave one 5-bit step after blend
         * and the most negative dither (-4) to distinguish black clear. */
        if (ch==2 && ((((9*8*gs)>>7)*alpha)>>7)<12) return -ENOTSUP;
        color |= multiplier(gs) << (16-8*ch);
    }
    *out = color;
    return 0;
}

int dotr_rose_prepare_inner(const dotr_rose_pair_t *pair, unsigned side,
                            const dotr_title_rose_input_t *s,
                            const dotr_title_rose_camera_t *camera, dotr_rose_batch_t *batch) {
    dotr_rose_point_t points[6];
    uint32_t colors[6];
    if (!batch) return -EINVAL;
    int status = dotr_rose_pose(pair,side,s,points);
    if (status<0) return status;
    status = material_color(&pair->mesh[side],s,&colors[0]);
    if (status<0) return status;
    for (unsigned i=1; i<6; ++i) colors[i]=colors[0];
    status = dotr_rose_vertices(pair,side,camera,points,colors,batch->vertices);
    if (status<0) return status;
    /* The source VU packs screen coordinates with FTOI4 after XYOFFSET. The native
     * pass samples at pixel centers, half a pixel after the GS sample. */
    for (unsigned i=0; i<14; ++i) {
        pvr_vertex_t *v = &batch->vertices[i];
        float x = v->x + 1728.0f, y = v->y + 1824.0f;
        if (!(x>=0 && x<4096 && y>=0 && y<4096)) return -ERANGE;
        v->x = (int)(x*16)*(1.0f/16) - 1727.5f;
        v->y = (int)(y*16)*(1.0f/16) - 1823.5f;
    }
    return 0;
}
