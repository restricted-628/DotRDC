#include "title_rose_mesh.h"

#include <dc/pvr_chunk_model.h>
#include <errno.h>
#include <string.h>

#include "title_roses.generated.h"

/* The game owns these angle and matrix operations and their rounding. */
extern int64_t RhGeom_RotationInterpolate(int32_t, int32_t, float, float);
extern float RhMath_SinI(int32_t), RhMath_CosI(int32_t);
extern void RhGeom_GetRotXYZMatrix(void *, void *);
extern void RhGeom_MulMatrix(void *, void *);

static int read_mesh(dotr_rose_mesh_t *m, const unsigned char *data, const unsigned short *at) {
    pvr_chunk_model_t model = {
        .vertex_words = (const uint32_t *)(data+at[0]), .vertex_word_count = 21,
        .polygon_words = (const uint16_t *)(data+at[1]), .polygon_word_count = 101,
        .radius = 18
    };
    pvr_chunk_model_view_t view;
    if (pvr_chunk_model_open(&model,&view) || view.info.vertex_entries != 6 ||
        view.info.strips != 3 || view.info.index_references != 14) return -EBADMSG;
    for (unsigned i=0; i<6; ++i) {
        pvr_chunk_vertex_attributes_t vertex;
        if (pvr_chunk_model_vertex_attributes_get(&view,i,&vertex)) return -EBADMSG;
        m->xyz[i][0] = vertex.position.x;
        m->xyz[i][1] = vertex.position.y;
        m->xyz[i][2] = vertex.position.z;
        int16_t normal[3];
        memcpy(normal,data+at[2]+20*i+8,sizeof(normal));
        for (unsigned j=0; j<3; ++j) m->normal[i][j] = normal[j];
    }
    memcpy(m->material,data+at[3],sizeof(m->material));
    pvr_chunk_iterator_t records;
    if (pvr_chunk_polygon_iterator_init(&records,model.polygon_words,model.polygon_word_count))
        return -EBADMSG;
    unsigned used = 0;
    pvr_chunk_record_t r;
    int status;
    while ((status = pvr_chunk_iterator_next(&records,&r)) == 1) {
        if (r.record_class != PVR_CHUNK_RECORD_STRIP) continue;
        pvr_chunk_strip_iterator_t iterator;
        pvr_chunk_strip_view_t strip;
        if (pvr_chunk_strip_iterator_init(&iterator,&r) ||
            pvr_chunk_strip_iterator_next(&iterator,&strip) != 1 ||
            iterator.remaining_strips || strip.reversed || strip.vertex_count > 14-used)
            return -EBADMSG;
        for (unsigned i=0; i<strip.vertex_count; ++i) {
            pvr_chunk_strip_attributes_t v;
            if (pvr_chunk_strip_attributes_get(&strip,i,&v) || v.index >= 6 ||
                !(v.present & PVR_CHUNK_STRIP_ATTR_UV0)) return -EBADMSG;
            m->corners[used++] = (dotr_rose_corner_t){
                .index=v.index, .end=i+1==strip.vertex_count, .u=v.uv[0][0], .v=v.uv[0][1]
            };
        }
    }
    return status==0 && used==14 ? 0 : -EBADMSG;
}

int dotr_rose_pair_open(dotr_rose_pair_t *pair, const void *geometry, size_t bytes) {
    if (!pair) return -EINVAL;
    pair->ready = false;
    if (!geometry || (uintptr_t)geometry%4 || bytes!=geometry_size) return -EINVAL;
    const unsigned char *data = geometry;
    for (unsigned i=0; i<2; ++i) {
        int status = read_mesh(&pair->mesh[i],data,offsets[i]);
        if (status < 0) return status;
    }
    memcpy(pair->angle,data+yaw_offset,sizeof(pair->angle));
    pair->ready = true;
    return 0;
}

static void rotate(const float matrix[16], const float v[3], float out[3]) {
    for (unsigned i=0; i<3; ++i)
        out[i] = matrix[i]*v[0] + matrix[4+i]*v[1] + matrix[8+i]*v[2];
}

int dotr_rose_pose(const dotr_rose_pair_t *pair, unsigned side,
                   const dotr_title_rose_input_t *s, dotr_rose_point_t points[6]) {
    if (!pair || !pair->ready || side>=2 || !s || !points) return -EINVAL;
    if (!(s->frame==-1 || (s->frame>=0 && s->frame<=200))) return -ERANGE;
    if (!(s->scale[0]>0) || !__builtin_isfinite(s->scale[0]) ||
        s->scale[0]!=s->scale[1] || s->scale[0]!=s->scale[2]) return -ENOTSUP;
    int angle = 0;
    if (s->frame>=0) {
        unsigned key = (unsigned)s->frame;
        angle = pair->angle[key];
        float weight = s->frame-key;
        if (weight>0)
            angle = (int)RhGeom_RotationInterpolate(angle,pair->angle[key+1],1-weight,weight);
    }
    const float sn = RhMath_SinI(angle), cs = RhMath_CosI(angle);
    float matrix[16] = {cs,0,-sn,0, 0,1,0,0, sn,0,cs,0, 0,0,0,1};
    /* Source object transform is outer rotation/translation, then local
     * rotation/scale, then the root animation. Keep the game matrix stack free. */
    const int32_t *rotations[2] = {s->local_rotation,s->rotation};
    for (unsigned i=0; i<2; ++i) {
        const int32_t *r = rotations[i];
        if (r[0] || r[1] || r[2]) {
            float m[16];
            RhGeom_GetRotXYZMatrix(m,(void *)r);
            RhGeom_MulMatrix(m,matrix);
            memcpy(matrix,m,sizeof(m));
        }
    }
    const dotr_rose_mesh_t *mesh = &pair->mesh[side];
    for (unsigned i=0; i<6; ++i) {
        rotate(matrix,mesh->xyz[i],points[i].xyz);
        rotate(matrix,mesh->normal[i],points[i].normal);
        for (unsigned j=0; j<3; ++j)
            points[i].xyz[j] = points[i].xyz[j]*s->scale[0]+s->position[j];
    }
    return 0;
}

int dotr_rose_vertices(const dotr_rose_pair_t *pair, unsigned side,
                       const dotr_title_rose_camera_t *camera,
                       const dotr_rose_point_t points[6], const uint32_t colors[6],
                       pvr_vertex_t output[14]) {
    if (!pair || !pair->ready || side>=2 || !camera || !points || !colors || !output) return -EINVAL;
    /* RhGeom_CreateCameraMatrix2 inverts the right and up axes for +Z. */
    float projected[6][3];
    for (unsigned i=0; i<6; ++i) {
        const float *p = points[i].xyz;
        float depth = 50.0f+p[2];
        if (!(depth>=1 && depth<=512) || !__builtin_isfinite(p[0]) || !__builtin_isfinite(p[1]))
            return -ERANGE;
        float inv = 1.0f/depth;
        projected[i][0] = 320.0f-(camera->focal_x*p[0])*inv;
        projected[i][1] = 224.0f-(camera->focal_y*p[1])*inv;
        projected[i][2] = inv;
    }
    for (unsigned i=0; i<14; ++i) {
        dotr_rose_corner_t v = pair->mesh[side].corners[i];
        const float *p = projected[v.index];
        output[i] = (pvr_vertex_t){
            .flags=v.end?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
            .x=p[0],.y=p[1],.z=p[2],.u=v.u,.v=v.v,.argb=colors[v.index]
        };
    }
    return 0;
}

int dotr_rose_bind(dotr_rose_batch_t *batch, const pvr_txr_surface_t *texture) {
    if (!batch || !texture || !texture->vram || texture->width!=128 || texture->height!=64 ||
        texture->format!=PVR_TXR_SURFACE_ARGB1555 || texture->layout!=PVR_TXR_SURFACE_TWIDDLED ||
        texture->mipmapped || texture->byte_size!=16384 || texture->capacity<16384) return -EINVAL;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_ARGB1555,128,64,texture->vram,PVR_FILTER_BILINEAR);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.gen.shading = true;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.depth.comparison = PVR_DEPTHCMP_GREATER;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    /* Both original streams use GS ALPHA 0x48, (Cs-0)*As+Cd. Menu opacity
     * belongs to the later sprite over the completed, cleared model layer. */
    c.blend.src = PVR_BLEND_SRCALPHA;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&batch->header,&c);
    return 0;
}

int dotr_rose_submit(const dotr_rose_batch_t *batch) {
    _Static_assert(sizeof(dotr_rose_batch_t)==15*32,"one header and fourteen vertices");
    if (!batch) return -EINVAL;
    if (pvr_prim(batch,sizeof(*batch))<0) return errno ? -errno : -EIO;
    return 0;
}
