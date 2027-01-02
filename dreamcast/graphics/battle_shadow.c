#include "battle_shadow.h"
#include "native_pvr.h"
#include <dc/pvr_frustum.h>
#include <errno.h>
#include <sh4zam/shz_scalar.h>
#include <string.h>
#include <sh4der/sh4dow_dc.h>
#include <sh4der_kos_geometry.h>
#include "dreamcast/model_placement.h"

extern int SzModel_IsModelDisp(int);
extern int8_t SzModel_GetModelType(int);
extern int SzModel_GetAlpha(int);
extern int SzModel_GetPos(int, void *);
extern int SzView_InqStraightLight(int, int);
extern int SzView_GetStraightLightVector(int, int, int, void *);
#include "dreamcast/geom_transform.h"
extern void RhGeom_MulMatrixVector(void *, void *, void *);

/* Three 160x112 light cameras in one RGB565 render. White gutters keep
 * bilinear taps from reaching another caster. Black opaque silhouettes
 * avoid repeatedly darkening the same pixel for overlapping triangles. */
enum { WIDTH=512, HEIGHT=128, CELL_W=160, CELL_H=112, BORDER=8 };

typedef struct {
    dotr_battle_shadow_t *pass;
    const dotr_battle_frame_t *held;
    dotr_practice_model_work_t *work;
    dotr_battle_contacts_t *contacts;
} capture_t;

static int error(void) { return errno ? -errno : -EIO; }

static pvr_frustum_t viewport(const dotr_model_view_t *v) {
    return (pvr_frustum_t){.object_to_screen={{1},{0,1},{0,0,0,1},{0,0,1}},
        .right=v->width, .bottom=v->height, .w_near=v->near_depth+.01f, .w_far=v->far_depth-.01f};
}

/* Both paths clip in (X,Y,W) before division. Cell offsets are in pixels. */
static int triangle(dotr_field_packet_buffer_t *span, const pvr_frustum_t *f,
                    pvr_vertex_t tri[3], int x, int y) {
    tri[0].flags = tri[1].flags = PVR_CMD_VERTEX;
    tri[2].flags = PVR_CMD_VERTEX_EOL;
    pvr_vertex_t *dst = (void *)((uint8_t *)span->packets + span->bytes);
    pvr_frustum_clip_result_t result;
    size_t room = (span->capacity - span->bytes) / sizeof(*dst);
    if(pvr_frustum_clip_triangle(dst, room, tri, f, PVR_FRUSTUM_CLIP_ALL, &result) < 0)
        return error();
    for(size_t i=0; i<result.output_vertices; ++i) {
        dst[i].x += x;
        dst[i].y += y;
    }
    span->bytes += sizeof(*dst) * result.output_vertices;
    return 0;
}

static int silhouette(dotr_field_packet_buffer_t *out, unsigned offset,
        const dotr_model_view_t *view, const dotr_retained_field_mesh_t *mesh,
        const retained_model_work_t *work) {
    const pvr_frustum_t f = viewport(view);
    if(out->capacity < sizeof(pvr_poly_hdr_t)) return -ENOSPC;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_OP_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    pvr_poly_compile(out->packets, &c);
    out->bytes = sizeof(pvr_poly_hdr_t);
    /* This projection is private to one light. Cache the inside test and
     * reciprocal per shared vertex; leave X/Y/W intact for crossing faces. */
    for(size_t i=0;i<mesh->projected_count;++i)
        work->vertices[i].q=0;
    for(size_t i=0; i<dotr_mesh_strips(mesh); ++i) {
        size_t count;
        const uint16_t *idx;
        if(mesh->actor) {
            count = mesh->actor->strips[i].count;
            idx = mesh->actor->indices + mesh->actor->strips[i].first;
        } else {
            count = mesh->cache->strips[i].vertex_count;
            idx = mesh->cache->source_indices + mesh->cache->strips[i].first_vertex;
        }
        bool inside = true;
        for(unsigned k=0; k<count; ++k) {
            if(idx[k] >= mesh->projected_count || !work->accepted[idx[k]]) return -EBADMSG;
            dotr_model_vertex_t *vertex = &work->vertices[idx[k]];
            if(!vertex->q) {
                const float *p = vertex->screen;
                vertex->q = p[2]>=f.w_near && p[2]<=f.w_far && p[0]>=0 &&
                    p[0]<=f.right*p[2] && p[1]>=0 && p[1]<=f.bottom*p[2] ? 1.f/p[2] : -1.f;
            }
            if(vertex->q<0) inside = false;
        }
        if(inside) {
            if(count > (out->capacity-out->bytes)/sizeof(pvr_vertex_t)) return -ENOSPC;
            pvr_vertex_t *dst = (void *)((uint8_t *)out->packets + out->bytes);
            for(unsigned k=0; k<count; ++k) {
                const float *p = work->vertices[idx[k]].screen;
                float q = work->vertices[idx[k]].q;
                dst[k] = (pvr_vertex_t){.flags=k+1==count?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                    .x=(int)offset+p[0]*q, .y=BORDER+p[1]*q, .z=q, .argb=0xff000000};
            }
            out->bytes += count*sizeof(*dst);
        } else for(unsigned k=2; k<count; ++k) {
            _Alignas(32) pvr_vertex_t tri[3];
            for(unsigned n=0; n<3; ++n) {
                const float *p = work->vertices[idx[k-2+n]].screen;
                tri[n] = (pvr_vertex_t){.x=p[0], .y=p[1], .z=p[2], .argb=0xff000000};
            }
            int rc = triangle(out, &f, tri, offset, BORDER);
            if(rc) return rc;
        }
    }
    if(out->bytes == sizeof(pvr_poly_hdr_t)) out->bytes = 0;
    return 0;
}

static int receiver(dotr_field_packet_buffer_t *out, pvr_txr_surface_t *surface,
        const dotr_model_view_t *view, unsigned offset, const dotr_stage_draw_t *draw,
        float inverse[16], const float position[4], const float light[4], int alpha) {
    if(out->capacity-out->bytes < sizeof(pvr_poly_hdr_t)) return -ENOSPC;
    size_t start = out->bytes;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(surface),
                     WIDTH, HEIGHT, surface->vram, PVR_FILTER_BILINEAR);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.txr.env = PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp = PVR_UVCLAMP_UV;
    c.blend.src = PVR_BLEND_DESTCOLOR;
    c.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile((void *)((uint8_t *)out->packets+start), &c);
    out->bytes += sizeof(pvr_poly_hdr_t);
    const pvr_frustum_t f = viewport(view);
    _Alignas(32) pvr_vertex_t edge[2][2];
    /* The original uses seven eighths, with a shared attenuation per row. */
    for(unsigned row=0; row<=7; ++row) {
        float t = row*.125f;
        float midpoint[3] = {0};
        pvr_vertex_t *next = edge[row&1];
        for(unsigned side=0; side<2; ++side) {
            _Alignas(16) float p[] = {(side ? .4f : -.4f)*draw->distance,
                (.56f*t-.28f)*draw->distance, 0, 1};
            _Alignas(16) float world[4], eye[4], screen[4];
            RhGeom_MulMatrixVector(world, inverse, p);
            float shift = (draw->plane-world[1])/light[1];
            for(unsigned j=0; j<3; ++j) {
                world[j] += light[j]*shift;
                midpoint[j] += world[j]*.5f;
            }
            world[3] = 1;
            RhGeom_MulMatrixVector(eye, (void *)view->world_to_view, world);
            RhGeom_MulMatrixVector(screen, (void *)view->view_to_screen, eye);
            next[side] = (pvr_vertex_t){.x=screen[0], .y=screen[1], .z=screen[3],
                .u=(float)(int)(offset+side*CELL_W)/WIDTH, .v=(BORDER+t*CELL_H)/HEIGHT};
        }
        float sq = 0;
        for(unsigned j=0; j<3; ++j) {
            float d = midpoint[j]-position[j];
            sq += d*d;
        }
        float gain = sq>1 ? 1e11f/(sq*sq*shz_sqrtf(sq)) : 1;
        unsigned opacity = (unsigned)((alpha>>1)*(gain<1 ? gain : 1));
        next[0].argb = next[1].argb = (opacity*2u)*0x01010101u;
        if(!row) continue;
        pvr_vertex_t *prev = edge[(row-1)&1];
        _Alignas(32) pvr_vertex_t tri[] = {prev[0], prev[1], next[0]};
        int rc = triangle(out, &f, tri, 0, 16);
        if(rc) return rc;
        tri[0] = next[1];
        rc = triangle(out, &f, tri, 0, 16);
        if(rc) return rc;
    }
    if(out->bytes == start + sizeof(pvr_poly_hdr_t)) out->bytes = start;
    return 0;
}

/* The checkerboard is flat. Follow the two lowest joint spheres from
 * the first pose so a moving wing or weapon cannot steal a foot shadow. */
static int contacts(capture_t *ctx, const dotr_stage_draw_t *draw,
                    const dotr_practice_draw_view_t *view, dotr_scene_model_frame_t *frame,
                    const dotr_practice_model_draw_t *model, const float light[4], int alpha) {
    dotr_retained_draw_inputs_t input;
    if(!dotr_szmodel_capture_retained_shot(draw->slot, &input, &model->source)) return -ENODATA;
    dotr_practice_model_state_t st;
    int rc = dotr_practice_model_prepare(&st, model, view, ctx->work, &input);
    if(rc || st.lighting.suppress_base_draw) return rc;
    _Alignas(16) static const float identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    _Alignas(16) float basis[16];
    dotr_model_to_view(basis, identity, &st.placement);
    const dotr_practice_model_asset_t *asset = model->asset;
    dotr_model_pose_t *pose = ctx->work->project.pose;
    if(!model->spheres || asset->node_count > ctx->work->project.pose_capacity ||
       !dotr_model_pose_build(pose, asset->skeleton, asset->node_count, basis, &st.motion, NULL))
        return -EINVAL;

    unsigned actor = model != ctx->held->actors[0];
    const dotr_practice_actor_view_t *held = ctx->held->views[actor];
    if(!held || !held->plan) return -ESTALE;
    uint16_t *anchors = ctx->contacts->anchors[actor];
    if(ctx->contacts->actor_id[actor] != held->plan->physical_id) {
        ctx->contacts->actor_id[actor] = held->plan->physical_id;
        anchors[0] = anchors[1] = 0;
    }
    bool choose = !anchors[0] && !anchors[1];
    float feet[2][3] = {{0,1e9f,0},{0,1e9f,0}}, radius[2] = {0};
    for(unsigned j=0; j < (choose ? asset->node_count : 2); ++j) {
        unsigned i = choose ? j : anchors[j];
        if(!i || i >= asset->node_count) continue;
        const dotr_model_node_sphere_t *sphere = model->spheres + i;
        if(sphere->radius <= 0 || (asset->skeleton[i].flags & 0x8000)) continue;
        const float *m = pose[i].position_basis, *s = pose[i].cumulative_scale;
        float p[3];
        for(unsigned k=0; k<3; ++k)
            p[k] = m[k]*s[0]*sphere->center[0] + m[k+4]*s[1]*sphere->center[1] +
                   m[k+8]*s[2]*sphere->center[2] + m[k+12];
        float r = sphere->radius * st.motion.translation_factor * shz_fmaxf(s[0], shz_fmaxf(s[1], s[2]));
        unsigned side = choose ? (p[0]-basis[12])*basis[0] + (p[2]-basis[14])*basis[2] > 0 : j;
        if(p[1]-r < feet[side][1]-radius[side]) {
            memcpy(feet[side], p, sizeof p);
            radius[side] = r;
            anchors[side] = i;
        }
    }

    const float up[] = {0,1,0}, floor[] = {0,draw->plane,0}, forward[] = {basis[8],0,basis[10]};
    sh4dow_foot_params_t params;
    sh4dow_foot_params_default(&params);
    sh4dow_foot_params_scale(&params, 130);
    params.lift = .20f;
    params.fade_height = 85;
    pvr_txr_surface_t *mask = &ctx->contacts->surface;
    dotr_field_packet_buffer_t *out = &frame->ordered;
    const pvr_frustum_t f = viewport(&view->view);
    size_t before = out->bytes;
    for(unsigned k=0; k<2; ++k) {
        if(!radius[k]) continue;
        feet[k][1] -= radius[k];
        sh4dow_foot_t foot = {.away={-light[0],-light[1],-light[2]}};
        sh4dow_foot_place(&foot, &params, feet[k], radius[k], forward, up);
        _Alignas(32) pvr_vertex_t q[4];
        int n = sh4der_kos_foot_vertices(&foot, &params, floor, up, up, forward, alpha*3/5, q, 4);
        if(n < 0) return error();
        if(!n) continue;
        if(!mask->vram) {
            _Alignas(32) static uint16_t tex[1024];
            if(sh4der_kos_foot_alpha4444(tex, 1024, 32) < 0 ||
               pvr_txr_surface_alloc(mask, 32, 32, PVR_TXR_SURFACE_ARGB4444,
                                     PVR_TXR_SURFACE_LINEAR, false) < 0) return error();
            if(pvr_txr_surface_upload(mask, tex, sizeof tex, PVR_TXR_TRANSFER_SQ) < 0) {
                rc = error();
                pvr_txr_surface_release(mask);
                return rc;
            }
        }
        if(out->bytes == before) {
            if(out->capacity - out->bytes < 32) return -ENOSPC;
            pvr_poly_cxt_t c;
            pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(mask),
                             32, 32, mask->vram, PVR_FILTER_BILINEAR);
            c.gen.culling = PVR_CULLING_NONE;
            c.gen.fog_type = PVR_FOG_DISABLE;
            c.depth.write = PVR_DEPTHWRITE_DISABLE;
            c.txr.env = PVR_TXRENV_MODULATEALPHA;
            c.txr.uv_clamp = PVR_UVCLAMP_UV;
            c.blend.src = PVR_BLEND_SRCALPHA;
            c.blend.dst = PVR_BLEND_INVSRCALPHA;
            pvr_poly_compile((void *)((uint8_t *)out->packets + out->bytes), &c);
            out->bytes += 32;
        }
        for(unsigned i=0; i<4; ++i) {
            _Alignas(16) float w[] = {q[i].x,q[i].y,q[i].z,1}, eye[4], screen[4];
            RhGeom_MulMatrixVector(eye, (void *)view->world_to_view, w);
            RhGeom_MulMatrixVector(screen, (void *)view->view.view_to_screen, eye);
            q[i].x = screen[0];
            q[i].y = screen[1];
            q[i].z = screen[3];
        }
        for(unsigned i=0; i<2; ++i) {
            _Alignas(32) pvr_vertex_t tri[] = {q[i],q[i+1],q[i+2]};
            rc = triangle(out, &f, tri, 0, 16);
            if(rc) return rc;
        }
    }
    if(out->bytes == before+32) out->bytes = before;
    return 0;
}

static int cast(void *data, const dotr_stage_draw_t *draw, const dotr_practice_draw_view_t *view,
                dotr_scene_model_frame_t *frame) {
    capture_t *ctx = data;
    dotr_battle_shadow_t *pass = ctx->pass;
    if(draw->kind != DOTR_STAGE_SHADOW) return -ENOTSUP;
    if(!SzModel_IsModelDisp(draw->slot)) return 0;
    if(pass->count >= 3) return -EOVERFLOW;
    const dotr_practice_model_draw_t *model = NULL;
    if(draw->slot == 7) {
        if(ctx->contacts) return 0; /* The ring itself rests on the floor. */
        dotr_scene_models_t scene;
        int rc = dotr_battle_fields_scene(ctx->held->fields, ctx->held->lease, &scene);
        if(rc) return rc;
        model = scene.slots[7];
    } else for(unsigned i=0; i<2; ++i) {
        const dotr_practice_model_draw_t *actor = ctx->held->actors[i];
        if(actor && actor->asset->slot == draw->slot) model = actor;
    }
    if(!model) return -ESTALE;
    int set = SzModel_GetModelType(draw->slot);
    if(!SzView_InqStraightLight(0, set)) set = 9;
    _Alignas(16) float light[4], position[4], eye[4], direction[4], inverse[16];
    if(!SzView_GetStraightLightVector(0, set, 0, light) ||
       !SzModel_GetPos(draw->slot, position)) return -ENODATA;
    int alpha = SzModel_GetAlpha(draw->slot);
    if(alpha < 0 || alpha > 255) return -ERANGE;
    if(!alpha || light[1] <= 0) return 0;
    if(ctx->contacts) return contacts(ctx, draw, view, frame, model, light, alpha);
    if(light[1] >= 1) {
        light[1] *= .999999f;
        light[2] = .000001f;
    }
    for(unsigned j=0; j<3; ++j) {
        eye[j] = position[j]+light[j]*draw->distance;
        direction[j] = -light[j];
    }
    eye[3] = 1;
    direction[3] = 0;
    dotr_practice_draw_view_t camera = *view;
    dotr_camera_pair(camera.world_to_view, inverse, eye, direction, 0);
    dotr_model_view_t *v = &camera.view;
    memcpy(v->world_to_view, camera.world_to_view, sizeof camera.world_to_view);
    const float projection[4][4] = {{200},{0,200},{80,56,0,1},{0,0,1}};
    memcpy(v->view_to_screen, projection, sizeof projection);
    v->width = CELL_W;
    v->height = CELL_H;
    v->focal_distance = 200;
    v->screen_to_world_y[0] = inverse[1]/200;
    v->screen_to_world_y[1] = inverse[5]/200;
    v->screen_to_world_y[2] = inverse[13];
    v->screen_to_world_y[3] = inverse[9] - .4f*inverse[1] - .28f*inverse[5];
    camera.volume = (dotr_model_volume_t){v->near_depth, v->far_depth, 800, 640, 448,
        2046.f*2046+800*800, 320*320+800*800, 224*224+800*800};
    dotr_retained_draw_inputs_t input;
    if(!dotr_szmodel_capture_retained_shot(draw->slot, &input, &model->source)) return -ENODATA;
    dotr_practice_model_state_t state;
    int rc = dotr_practice_model_prepare(&state, model, &camera, ctx->work, &input);
    if(rc) return rc;
    state.homogeneous = true;
    rc = dotr_practice_model_project(&state, &camera, NULL, NULL, ctx->work);
    if(rc<=0) return rc;
    unsigned x = BORDER+pass->count*(CELL_W+BORDER);
    dotr_field_packet_buffer_t *mask = &pass->mask[pass->count];
    /* With a contiguous workspace let each projected silhouette consume
     * only its emitted strips, not a third of the worst-case reservation. */
    if(pass->count < 2) {
        dotr_field_packet_buffer_t *next = mask + 1;
        if((uint8_t *)mask->packets + mask->capacity == next->packets &&
           !next->bytes && next->capacity <= SIZE_MAX - mask->capacity) {
            mask->capacity += next->capacity;
            next->packets = (uint8_t *)mask->packets + mask->capacity;
            next->capacity = 0;
        }
    }
    rc = silhouette(mask, x, v, &model->mesh, &ctx->work->project);
    if(rc || !mask->bytes) return rc;
    if(!pass->surface.vram && pvr_txr_surface_alloc(&pass->surface, WIDTH, HEIGHT,
        PVR_TXR_SURFACE_RGB565, PVR_TXR_SURFACE_LINEAR, false) < 0) return error();
    if(pass->count < 2 && !(mask+1)->capacity) {
        mask[1].packets = (uint8_t *)mask->packets + mask->bytes;
        mask[1].capacity = mask->capacity - mask->bytes;
        mask->capacity = mask->bytes;
    }
    ++pass->count;
    return receiver(&frame->ordered, &pass->surface, &view->view, x, draw,
                    inverse, position, light, alpha);
}

int dotr_battle_shadow_record(dotr_battle_shadow_t *pass, const dotr_battle_frame_t *held,
        dotr_practice_model_work_t *work, dotr_scene_model_frame_t *display,
        const dotr_scene_model_frame_t *scratch) {
    if(!pass || !held || !work || !dotr_scene_spans_valid(display) ||
       !dotr_scene_spans_valid(scratch)) return -EINVAL;
    if(pass->count || pass->surface.vram) return -EBUSY;
    pass->mask[0] = scratch->opaque;
    pass->mask[1] = scratch->cutout;
    pass->mask[2] = scratch->ordered;
    const dotr_field_packet_buffer_t *lists[] = {&display->opaque,&display->cutout,&display->ordered};
    for(unsigned i=0; i<3; ++i) {
        if(pass->mask[i].bytes) return -EINVAL;
        for(unsigned j=0; j<3; ++j) {
            uintptr_t a=(uintptr_t)pass->mask[i].packets, b=(uintptr_t)lists[j]->packets;
            if(a < b+lists[j]->capacity && b < a+pass->mask[i].capacity) return -EINVAL;
        }
    }
    capture_t ctx = {pass, held, work, dotr_battle_contacts(held->fields, held->lease)};
    return dotr_battle_fields_capture(held->fields, held->lease, display, work, cast, &ctx);
}

static int finished(const pvr_render_ticket_t *ticket) {
    if(!ticket || !ticket->id) return 0;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(ticket, &stage)<0) return error();
    return stage < PVR_RENDER_STAGE_COMPLETE ? -EAGAIN : 0;
}

int dotr_battle_shadow_resolve(dotr_battle_shadow_t *pass, const pvr_render_ticket_t *preceding) {
    if(pass->uncertain) return -EIO;
    if(!pass->count || pass->producer.id) return finished(&pass->producer);
    int rc = finished(preceding);
    if(rc) return rc;
    if(pvr_check_ready()<0) return -EAGAIN;
    if(pvr_wait_ready()<0 || pvr_txr_surface_begin_render(&pass->surface, WIDTH, HEIGHT)<0)
        return error();
    pass->uncertain = true;
    const pvr_background_plane_t bg = {.depth = 0x1p-26f, .vertices = {
        {0,0,0x1p-26f,0x00ffffff}, {2*WIDTH,0,0x1p-26f,0x00ffffff}, {0,2*HEIGHT,0x1p-26f,0x00ffffff}}};
    if(pvr_scene_set_background_plane(&bg)<0 || pvr_list_begin(PVR_LIST_OP_POLY)<0) rc = error();
    else {
        for(unsigned i=0; !rc && i<pass->count; ++i)
            if(pvr_prim(pass->mask[i].packets, pass->mask[i].bytes)<0) rc = error();
        if(pvr_list_finish()<0 && !rc) rc = error();
    }
    /* Only the opaque pass has mask geometry. Close the remaining tile
     * passes before asking the driver for the render-to-texture ticket. */
    if(dotr_pvr_enter_ordered_pass()<0) return error();
    if(pvr_scene_finish_tracked(&pass->producer)<0) return error();
    if(!pass->producer.id || !pass->producer.to_texture ||
       pass->producer.target != pass->surface.vram || pass->producer.width != WIDTH ||
       pass->producer.height != HEIGHT || pass->producer.stride != WIDTH ||
       (preceding && pass->producer.id <= preceding->id)) return -EIO;
    pass->uncertain = false;
    if(rc) return rc == -EAGAIN ? -EIO : rc;
    return finished(&pass->producer);
}

int dotr_battle_shadow_close(dotr_battle_shadow_t *pass) {
    if(pass->uncertain) return -EIO;
    int rc = finished(&pass->producer);
    if(rc) return rc;
    if(pass->surface.vram) pvr_txr_surface_release(&pass->surface);
    *pass = (dotr_battle_shadow_t){0};
    return 0;
}
