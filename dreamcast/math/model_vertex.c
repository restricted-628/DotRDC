#include <sh4zam/shz_scalar.h>
#include "model_weighted.h"
#include "model_transform.h"
#include "model_fog.h"

void dotr_model_prepare_directional(float out[3][3], const float world_to_view[4][4],
                                    const float world_directions[3][3], const float light_rgb[3][3])
{
    if (!world_directions) {
        __builtin_memset(out, 0, sizeof(float[3][3]));
        return;
    }

    shz_vec3_t view[3], rgb[3];
    const shz_vec3_t x = shz_vec3_init(world_to_view[0][0], world_to_view[0][1], world_to_view[0][2]);
    const shz_vec3_t y = shz_vec3_init(world_to_view[1][0], world_to_view[1][1], world_to_view[1][2]);
    const shz_vec3_t z = shz_vec3_init(world_to_view[2][0], world_to_view[2][1], world_to_view[2][2]);
    for (int i = 0; i < 3; ++i) {
        const float *world = world_directions[i];
        const float *color = light_rgb[i];
        view[i] = shz_vec3_add(shz_vec3_add(shz_vec3_scale(x, world[0]), shz_vec3_scale(y, world[1])),
                               shz_vec3_scale(z, world[2]));
        rgb[i] = shz_vec3_init(color[0], color[1], color[2]);
    }
    const float row[3][3] = {{view[0].x, view[1].x, view[2].x},
                             {view[0].y, view[1].y, view[2].y},
                             {view[0].z, view[1].z, view[2].z}};
    for (int col = 0; col < 3; ++col) {
        shz_vec3_t color = shz_vec3_add(shz_vec3_scale(rgb[0], row[col][0]),
                                        shz_vec3_scale(rgb[1], row[col][1]));
        color = shz_vec3_add(color, shz_vec3_scale(rgb[2], row[col][2]));
        out[col][0] = color.x;
        out[col][1] = color.y;
        out[col][2] = color.z;
    }
}

static uint8_t material_channel(float direct, const dotr_model_material_t *m, size_t ch)
{
    float lit = shz_fmaxf(direct, 0.0f) * m->diffuse[ch] + m->ambient[ch];
    return (uint8_t)shz_fmaxf(0.0f, shz_fminf(lit, shz_fminf(255.0f, m->ceiling[ch])));
}

/* Specialize the homogeneous path at the call site, without changing
 * the arithmetic shared with weighted and non-surface draws. */
static inline __attribute__((always_inline)) bool finish_position(const dotr_model_nonpoint_t *method,
                                 shz_vec4_t position, dotr_model_vertex_t *vertex,
                                 bool homogeneous, bool simple, bool no_fog)
{
    shz_vec4_t projected = position;
    float depth = position.w;
    if (!simple && method->clipped) {
        projected = project(method->view_to_screen, position);
        const float view[3] = {position.x, position.y, position.z};
        if (!homogeneous && dotr_model_clip_reject(&method->clip, view, projected.w))
            return false;
        depth = position.z;
    }
    if (!homogeneous && !(projected.w > 0.0f))
        return false;

    float world_y = 0.0f;
    dotr_model_fog_t fog = method->fog;
    if (!simple && method->height_fog) {
        const float *row = method->screen_to_world_y;
        world_y = ((row[0] * projected.x + row[1] * projected.y) +
                   row[2] * projected.z) + row[3] * projected.w;
    } else {
        fog.height_offset = fog.height_slope = 0.0f;
    }
    float q = homogeneous ? 1.0f : 1.0f / projected.w;
    vertex->screen[0] = projected.x * q;
    vertex->screen[1] = projected.y * q;
    vertex->screen[2] = homogeneous ? projected.w : projected.z * q;
    vertex->q = q;
    vertex->fog = no_fog ? 255 : dotr_model_fog_inline(&fog, depth, world_y);
    return true;
}

static inline __attribute__((always_inline)) void shade_vertex(dotr_model_vertex_t *vertex,
                                 shz_vec3_t light, const dotr_model_material_t *material)
{
    vertex->rgba[0] = material_channel(light.x, material, 0);
    vertex->rgba[1] = material_channel(light.y, material, 1);
    vertex->rgba[2] = material_channel(light.z, material, 2);
    vertex->rgba[3] = (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f, material->alpha));
}

/* The directional palette composes identical RGB columns when each
 * source light row is neutral. Preserve the RGB multiply/add order. */
static inline float neutral_light(const dotr_model_joint_t *joint, const int16_t normal[3])
{
    const float (*b)[3] = joint->normal_rgb;
    return (b[0][0] * normal[0] + b[1][0] * normal[1]) + b[2][0] * normal[2];
}

static inline void shade_neutral(dotr_model_vertex_t *vertex, float light,
                                 const dotr_model_material_t *material)
{
    uint8_t value = material_channel(light, material, 0);
    vertex->rgba[0] = vertex->rgba[1] = vertex->rgba[2] = value;
    vertex->rgba[3] = (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f, material->alpha));
}

/* Specialize the same influence loop for neutral and colored draws.
 * The neutral lanes are identical, so only the first one is consumed. */
static inline __attribute__((always_inline)) bool accumulate_vertex(
                                const dotr_model_nonpoint_t *method,
                                const dotr_model_joint_t *joints, size_t joint_count,
                                const dotr_model_influence_t *influences, size_t count,
                                bool weighted, const dotr_model_material_t *material,
                                dotr_model_vertex_t *vertex, bool neutral)
{
    shz_vec4_t position = shz_vec4_fill(0.0f);
    shz_vec3_t light = shz_vec3_fill(0.0f);
    for (size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &influences[i];
        if (input->joint >= joint_count)
            return false;
        const dotr_model_joint_t *joint = &joints[input->joint];
        shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
        shz_vec4_t transformed = skin_position(joint->position, point, method->joint_in_xmtrx);
        shz_vec3_t lit = neutral ? shz_vec3_fill(neutral_light(joint, input->normal)) :
                                   direct_rgb(joint->normal_rgb, input->normal);
        if (weighted) {
            float w = input->weight * (1.0f / 4096.0f);
            position = shz_vec4_add(position, shz_vec4_scale(transformed, w));
            light = shz_vec3_add(light, shz_vec3_scale(lit, w));
        } else {
            position = transformed;
            light = lit;
        }
    }

    if (!finish_position(method, position, vertex, method->homogeneous, false, false))
        return false;
    if (neutral)
        shade_neutral(vertex, light.x, material);
    else
        shade_vertex(vertex, light, material);
    return true;
}

static inline __attribute__((always_inline)) bool directional_pair(
        const dotr_model_nonpoint_t *method, const dotr_model_joint_t *joints,
        size_t joint_count, const dotr_model_influence_t *influences,
        const dotr_model_material_t *material, dotr_model_vertex_t *vertex, bool no_fog)
{
    const dotr_model_influence_t *a = influences, *b = influences + 1;
    if (a->joint >= joint_count || b->joint >= joint_count)
        return false;
    const dotr_model_joint_t *ja = joints + a->joint, *jb = joints + b->joint;
    const shz_vec4_t pa = project(ja->position, shz_vec4_init(a->xyz[0], a->xyz[1], a->xyz[2], 1.0f));
    const shz_vec4_t pb = project(jb->position, shz_vec4_init(b->xyz[0], b->xyz[1], b->xyz[2], 1.0f));
    /* Delay the weights until both FIPR transforms have released their registers. */
    const float wa = a->weight * (1.0f / 4096.0f);
    const float wb = b->weight * (1.0f / 4096.0f);
    shz_vec4_t p = shz_vec4_add(shz_vec4_fill(0.0f), shz_vec4_scale(pa, wa));
    p = shz_vec4_add(p, shz_vec4_scale(pb, wb));
    if (!finish_position(method, p, vertex, false, true, no_fog))
        return false;
    if (method->neutral_rgb) {
        const float light = neutral_light(ja, a->normal) * wa + neutral_light(jb, b->normal) * wb;
        shade_neutral(vertex, light, material);
    } else {
        /* Keep the influence order and defer all RGB work until projection succeeds. */
        shz_vec3_t light = shz_vec3_add(shz_vec3_fill(0.0f),
                shz_vec3_scale(direct_rgb(ja->normal_rgb, a->normal), wa));
        light = shz_vec3_add(light, shz_vec3_scale(direct_rgb(jb->normal_rgb, b->normal), wb));
        shade_vertex(vertex, light, material);
    }
    return true;
}

bool dotr_model_nonpoint_vertex(const dotr_model_nonpoint_t *method,
                                const dotr_model_joint_t *joints, size_t joint_count,
                                const dotr_model_influence_t *influences, size_t count,
                                bool weighted, const dotr_model_material_t *material,
                                dotr_model_vertex_t *vertex)
{
    if (count == 0 || (!weighted && count != 1))
        return false;

    /* Common packed actor pair. Project both joints before lighting so
     * the FIPR transforms need no live RGB accumulators or XMTRX swap. */
    if (count == 2 && !method->clipped && !method->height_fog &&
        !method->homogeneous && !method->joint_in_xmtrx) {
        return directional_pair(method, joints, joint_count, influences, material, vertex, false);
    }

    if (method->neutral_rgb)
        return accumulate_vertex(method, joints, joint_count, influences, count, weighted,
                                 material, vertex, true);
    return accumulate_vertex(method, joints, joint_count, influences, count, weighted,
                             material, vertex, false);
}

/* These are the exact disabled-depth coefficients from dotr_model_prepare_fog.
 * Only use this on screen-space paths with no height fog. */
static inline bool constant_fog(const dotr_model_nonpoint_t *method)
{
    return method->fog.depth_slope == 0.0f && method->fog.depth_offset == 255.0f;
}

void dotr_model_weighted_span(const dotr_model_nonpoint_t *method,
                              const dotr_model_joint_t *joints, size_t joint_count,
                              const uint8_t *cursor, size_t count,
                              const dotr_model_material_t *materials,
                              dotr_model_vertex_t *vertices, bool *accepted)
{
    /* Keep the two-joint projection in the loop. A multi-joint correction
     * can occur anywhere in the run and retains the scalar influence order. */
    const bool pairs = !method->clipped && !method->height_fog &&
                       !method->homogeneous && !method->joint_in_xmtrx;
    const bool no_fog = constant_fog(method);
    for (size_t i = 0; i < count; ++i) {
        const dotr_packed_skin_row_t *row = (const void *)cursor;
        const dotr_model_material_t *material = &materials[row->material];
        if (pairs && row->count == 2)
            accepted[i] = directional_pair(method, joints, joint_count, row->influences, material,
                                           vertices + i, no_fog);
        else
            accepted[i] = dotr_model_nonpoint_vertex(method, joints, joint_count, row->influences,
                                                       row->count, true, material, vertices + i);
        cursor += dotr_packed_skin_row_bytes(row);
    }
}

static inline __attribute__((always_inline)) void rigid_row(const dotr_model_nonpoint_t *method,
        const dotr_model_joint_t *joint, const dotr_model_rigid_row_t *row,
        const dotr_model_material_t *materials, dotr_model_vertex_t *vertex, bool *accepted,
        bool simple, bool neutral, bool no_fog, bool warm)
{
    const dotr_model_influence_t *input = &row->influence;
    const shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
    const shz_vec4_t position = skin_position(joint->position, point, warm);
    *accepted = finish_position(method, position, vertex, false, simple, no_fog);
    if (!*accepted)
        return;
    const dotr_model_material_t *material = &materials[row->material];
    if (neutral)
        shade_neutral(vertex, neutral_light(joint, input->normal), material);
    else
        shade_vertex(vertex, direct_rgb(joint->normal_rgb, input->normal), material);
}

/* Select once per run. For screen-space joints without height fog the
 * inner loop needs neither the view transform nor the world-height row. */
static inline __attribute__((always_inline)) void rigid_span(const dotr_model_nonpoint_t *method,
                           const dotr_model_joint_t *joint,
                           const dotr_model_rigid_row_t *rows, size_t count,
                           const dotr_model_material_t *materials,
                           dotr_model_vertex_t *vertices, bool *accepted, bool simple, bool neutral, bool no_fog)
{
#if SHZ_BACKEND == SHZ_SH4
    if(count > 2)
        __builtin_prefetch(rows + 2, 0, 0);
#endif
    /* Only the first row can require FIPR. The remaining rows share
     * the active joint in XMTRX and need no per-vertex dispatch. */
    rigid_row(method, joint, rows, materials, vertices, accepted,
              simple, neutral, no_fog, method->joint_in_xmtrx);
    for(size_t i = 1; i < count; ++i) {
#if SHZ_BACKEND == SHZ_SH4
        /* Stream the packed rigid rows two vertices ahead, as in the
         * first port. Never form a pointer past the last row. */
        if(i + 2 < count)
            __builtin_prefetch(rows + i + 2, 0, 0);
#endif
        rigid_row(method, joint, rows + i, materials, vertices + i, accepted + i,
                  simple, neutral, no_fog, true);
    }
}

void dotr_model_rigid_span(const dotr_model_nonpoint_t *method,
                           const dotr_model_joint_t *joint,
                           const dotr_model_rigid_row_t *rows, size_t count,
                           const dotr_model_material_t *materials,
                           dotr_model_vertex_t *vertices, bool *accepted)
{
    if (count == 0)
        return;
    if (!method->clipped && !method->height_fog) {
        if (method->neutral_rgb && constant_fog(method))
            rigid_span(method, joint, rows, count, materials, vertices, accepted, true, true, true);
        else if (method->neutral_rgb)
            rigid_span(method, joint, rows, count, materials, vertices, accepted, true, true, false);
        else
            rigid_span(method, joint, rows, count, materials, vertices, accepted, true, false, false);
    } else {
        rigid_span(method, joint, rows, count, materials, vertices, accepted, false, method->neutral_rgb, false);
    }
}

int dotr_model_surface_box(const dotr_model_joint_t *joint, const int16_t box[6],
                           const dotr_surface_planes_t *p) {
    unsigned common = 63;
    bool inside = true;
    for(unsigned i = 0; i < 8; ++i) {
        shz_vec4_t corner = shz_vec4_init(box[i&1 ? 3 : 0], box[i&2 ? 4 : 1],
                                          box[i&4 ? 5 : 2], 1.0f);
        shz_vec4_t q = skin_position(joint->position, corner, false);
        /* Six affine half spaces before perspective division. Leave a
         * one-pixel / one-depth-unit margin for FIPR vs FTRV rounding. */
        float margin = shz_fmaxf(1.0f, shz_fabsf(q.w));
        float dx = q.w * p->right - q.x, dy = q.w * p->bottom - q.y;
        common &= (q.x < -margin) | ((dx < -margin)<<1) |
                  ((q.y < -margin)<<2) | ((dy < -margin)<<3) |
                  ((q.w < p->near_w-1)<<4) | ((q.w > p->far_w+1)<<5);
        inside &= q.x > margin && dx > margin && q.y > margin && dy > margin &&
                  q.w > p->near_w+1 && q.w < p->far_w-1;
        if(!common && !inside) return 0;
    }
    return common ? -1 : inside;
}

/* For a plane in model space the maximum over an AABB occurs at the
 * endpoint selected by each coefficient's sign. Select once per mesh.
 * This keeps the group test independent of the caller's live XMTRX. */
typedef struct {
    shz_vec4_t plane;
    float slack;
    unsigned char x, y, z;
} surface_support_t;

static inline float surface_maximum(const surface_support_t *s, const int16_t *box)
{
    shz_vec4_t v = shz_vec4_init(box[s->x], box[s->y], box[s->z], 1.0f);
    const shz_vec4_t c = s->plane;
    return shz_fipr(c.x, c.y, c.z, c.w, v.x, v.y, v.z, v.w) + s->slack;
}

static unsigned surface_hidden_groups(const dotr_model_joint_t *joint,
                                       const dotr_surface_planes_t *p,
                                       const dotr_surface_groups_t *groups,
                                       uint8_t *outside)
{
    /* W, -W, X, right*W-X, Y, bottom*W-Y. Budget for rounding in
     * both transforms, including cancellation in the two differences.
     * Coordinates in the compact skin are signed 16-bit. */
    surface_support_t test[6];
    for(unsigned k = 0; k < 6; ++k) {
        float c[4], magnitude = 0;
        for(unsigned i = 0; i < 4; ++i) {
            const float *m = joint->position[i];
            float a = k < 2 ? m[3] : k < 4 ? m[0] : m[1];
            float b = k == 3 ? p->right*m[3] : k == 5 ? p->bottom*m[3] : 0;
            c[i] = k & 1 ? b-a : a;
            magnitude += (shz_fabsf(a) + shz_fabsf(b)) * (i == 3 ? 1 : 32768);
        }
        test[k] = (surface_support_t){
            shz_vec4_init(c[0],c[1],c[2],c[3]), magnitude * 0x1p-16f,
            c[0] < 0 ? 0 : 3, c[1] < 0 ? 1 : 4, c[2] < 0 ? 2 : 5
        };
    }
    unsigned hidden = 0;
    for(unsigned g = 0; g < groups->count; ++g) {
        const int16_t *box = groups->boxes[g];
        float high = surface_maximum(test, box);
        float low = -surface_maximum(test+1, box);
        /* Expand by at least one pixel across the entire depth range.
         * Ambiguous groups still use exact per-vertex clipping. */
        float margin = shz_fmaxf(1.0f, shz_fmaxf(high, -low));
        outside[g] = high < p->near_w-1 || low > p->far_w+1 ||
                     surface_maximum(test+2, box) < -margin ||
                     surface_maximum(test+3, box) < -margin ||
                     surface_maximum(test+4, box) < -margin ||
                     surface_maximum(test+5, box) < -margin;
        hidden += outside[g];
    }
    return hidden;
}

bool dotr_model_rigid_surface(const dotr_model_nonpoint_t *method,
                              const dotr_model_joint_t *joint,
                              const dotr_model_rigid_row_t *rows, size_t count,
                              const dotr_model_material_t *materials,
                              dotr_model_vertex_t *vertices, bool scene_saves_xmtrx,
                              const dotr_surface_planes_t *planes, unsigned char *codes,
                              dotr_surface_summary_t *summary, const uint8_t *shade_back,
                              const dotr_surface_groups_t *groups)
{
    const uint16_t *position_back = groups ? groups->position_back : NULL;
    const uint8_t *ids = NULL;
    uint8_t outside[128];
    if(planes && codes && groups && groups->count && !method->clipped) {
        if(groups->count > sizeof(outside)) return false;
        unsigned hidden = surface_hidden_groups(joint, planes, groups, outside);
        if(hidden == groups->count) {
            *summary = (dotr_surface_summary_t){63, 63, true};
            return true;
        }
        if(hidden) ids = groups->ids;
    }
    unsigned any = 0, common = codes ? 63 : 0;
    const bool neutral = method->neutral_rgb;
    const bool projected = !method->clipped && !method->height_fog;
    const bool clear = constant_fog(method);
#if SHZ_BACKEND == SHZ_SH4
    shz_mat4x4_t saved;
    if(count > 1) {
        if(!scene_saves_xmtrx)
            shz_xmtrx_store_4x4(&saved);
        shz_xmtrx_load_4x4((const void *)joint->position);
    }
#else
    (void)scene_saves_xmtrx;
#endif
    for(size_t i = 0; i < count; ++i) {
        const dotr_model_influence_t *input = &rows[i].influence;
        /* Every incident triangle is outside one plane. Set all six
         * rejection bits so its other corners (possibly also skipped)
         * retain that shared plane. Bit 6 ends any open strip run.
         * Bit 7 distinguishes skipped rows from real clip codes. */
        if(ids && outside[ids[i]]) {
            codes[i] = 255;
            any |= 63;
            continue;
        }
        /* Reuse a position only within this rigid draw. Seams may still
         * have distinct normals, materials and UVs. Codes from an earlier
         * vertex have already contributed to both clip reductions. */
        unsigned previous = planes && position_back ? position_back[i] : 0;
        if(previous && ids && codes[i-previous] == 255) previous = 0;
        if(previous) {
            const dotr_model_vertex_t *src = &vertices[i-previous];
            __builtin_memcpy(vertices[i].screen, src->screen, sizeof src->screen);
            vertices[i].fog = src->fog;
            vertices[i].q = 0;
            if(codes) codes[i] = codes[i-previous];
        } else {
            const shz_vec4_t point = shz_vec4_init(input->xyz[0], input->xyz[1], input->xyz[2], 1.0f);
            /* Keep the same FIPR/FTRV split as the general skin loop. */
            const shz_vec4_t position = skin_position(joint->position, point, i != 0);
            /* The spinning camera changes every position. When projection is
             * folded into the joint, W also gives the depth for distance fog. */
            if(projected) {
                vertices[i].screen[0] = position.x;
                vertices[i].screen[1] = position.y;
                vertices[i].screen[2] = position.w;
                vertices[i].fog = clear ? 255 : (uint8_t)shz_fmaxf(0.0f, shz_fminf(255.0f,
                    method->fog.depth_offset - position.w * method->fog.depth_slope));
                vertices[i].q = planes ? 0.0f : 1.0f;
            } else {
                finish_position(method, position, vertices + i, true, false, false);
                if(planes) vertices[i].q = 0; /* Strip pass computes reciprocal W on first use. */
            }
        }
        const unsigned back = shade_back ? shade_back[i] : 0;
        if(back && !(ids && codes[i-back] == 255)) {
            /* Both colors are aligned inside the vertex, even though the
             * array element type alone would allow byte alignment. */
            _Static_assert(offsetof(dotr_model_vertex_t, rgba) % 4 == 0, "aligned color");
            __builtin_memcpy(__builtin_assume_aligned(vertices[i].rgba, 4),
                             __builtin_assume_aligned(vertices[i-back].rgba, 4), 4);
        } else if(neutral)
            shade_neutral(vertices + i, neutral_light(joint, input->normal),
                          &materials[rows[i].material]);
        else
            shade_vertex(vertices + i, direct_rgb(joint->normal_rgb, input->normal),
                         &materials[rows[i].material]);
        if(planes && codes && !previous) {
            const float *p = vertices[i].screen;
            unsigned code = dotr_surface_code(p, planes, true);
            codes[i] = code;
            any |= code;
            common &= code;
        }
    }
    if(planes)
        *summary = (dotr_surface_summary_t){any, common, true};
#if SHZ_BACKEND == SHZ_SH4
    if(count > 1 && !scene_saves_xmtrx)
        shz_xmtrx_load_4x4(&saved);
#endif
    return true;
}
