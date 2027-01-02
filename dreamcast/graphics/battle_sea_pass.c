#include "battle_sea_pass.h"
#include "native_pvr.h"
#include <errno.h>
#include <string.h>

enum { IDLE, CAPTURED, UNCERTAIN, SUBMITTED, PUBLISHED };
/* A 320-wide reflection required a 512-wide target. Keep the full
 * vertical sample count and halve the allocation so attack textures
 * can coexist with the mirror. Camera and UVs scale independently. */
enum { WIDTH = 256, HEIGHT = 224, STORAGE_HEIGHT = 256 };
#include "dreamcast/geom_transform.h"

static int device_error(void) { return errno ? -errno : -EIO; }

static int reflected_camera(dotr_battle_sea_t *sea) {
    dotr_practice_draw_view_t *camera = &sea->camera;
    dotr_model_view_t *v = &camera->view;
    dotr_battle_mirror_t *m = &sea->mirror;
    /* The game has already reflected the eye, direction and roll. Retain
     * the angular frustum and scale only the pixel-space projection. */
    _Alignas(16) float matrix[16], inverse[16] = {[1]=__builtin_nanf("")};
    dotr_camera_pair(matrix, inverse, m->eye, m->direction, m->roll);
    memcpy(v->world_to_view, matrix, sizeof matrix);
    memcpy(camera->world_to_view, matrix, sizeof matrix);
    if(!(v->width > 0 && v->height > 0)) return -EINVAL;
    float (*p)[4] = v->view_to_screen;
    p[0][0] *= WIDTH / v->width;
    p[1][1] *= HEIGHT / v->height;
    p[2][0] *= WIDTH / v->width;
    p[2][1] *= HEIGHT / v->height;
    v->width = WIDTH;
    v->height = HEIGHT;
    if(!(p[0][0] > 0 && p[1][1] > 0)) return -ERANGE;
    float *row = v->screen_to_world_y;
    row[0] = inverse[1]/p[0][0];
    row[1] = inverse[5]/p[1][1];
    row[2] = inverse[13];
    row[3] = inverse[9] - p[2][0]*row[0] - p[2][1]*row[1];
    return 0;
}

static int subjects(dotr_sea_pass_t *pass, const dotr_practice_model_draw_t *const actors[2],
                    dotr_practice_model_work_t *work, const dotr_scene_surface_t *arena) {
    dotr_battle_sea_t *sea = &pass->sea;
    const dotr_battle_mirror_t *m = &sea->mirror;
    if(m->count < 3 || m->count > 5 || m->slots[0] != 15 ||
       m->slots[m->count-2] != 7 || m->slots[m->count-1] != 16) return -EINVAL;
    int rc = reflected_camera(sea);
    if(rc) return rc;
    /* Slot 15 is the screen-space coverage mesh, not an RGB subject. */
    for(unsigned i=1; i<m->count; ++i) {
        unsigned slot = m->slots[i];
        const dotr_practice_model_draw_t *model = NULL;
        unsigned alpha = 128;
        const float *light = NULL;
        if(i == m->count-1) {
            model = sea->ship;
            light = m->light;
        } else if(i == m->count-2) {
            model = sea->ring;
        } else {
            if(actors) for(unsigned j=0; j<2; ++j)
                if(actors[j] && actors[j]->asset && actors[j]->asset->slot == slot)
                    model = actors[j];
            alpha = m->actor_alpha[i-1];
            if(!alpha) continue;
        }
        if(!model || !model->asset || model->asset->slot != slot) return -ESTALE;
        dotr_retained_draw_inputs_t input;
        if(!dotr_szmodel_capture_reflection(slot, &input, &model->source, alpha, light))
            return -ENODATA;
        dotr_practice_model_state_t state;
        rc = dotr_practice_model_prepare(&state, model, &sea->camera, work, &input);
        if(rc) return rc;
        /* A reflection target has a single PVR fog colour. The defeat
         * animation fades each actor independently. Keep the per-actor
         * material gain and fog distances, but share the first visible
         * fogged subject's colour for this pass. */
        dotr_practice_light_state_t *fog = &state.lighting.light;
        if(pass->reflected.has_fog && (fog->depth_fog || fog->height_fog))
            memcpy(fog->fog_rgba, pass->reflected.fog_rgba, sizeof fog->fog_rgba);
        /* The ship and ring cross the reflected near plane. Keep XYZW
         * until clipping, just as for the same geometry in the main view. */
        if(model == sea->ring || model == sea->ship) {
            rc = dotr_scene_bind_surface(&state, &arena[slot]);
            if(rc) return rc;
        }
        rc = dotr_scene_append_prepared(&pass->reflected, &state, &sea->camera, work, NULL, NULL, 0);
        if(rc) return rc;
    }
    return 0;
}

static bool disjoint(const dotr_scene_model_frame_t *a, const dotr_scene_model_frame_t *b) {
    if(!a || !b || !dotr_scene_spans_valid(a) || !dotr_scene_spans_valid(b)) return false;
    const dotr_field_packet_buffer_t *x[] = {&a->opaque,&a->cutout,&a->ordered};
    const dotr_field_packet_buffer_t *y[] = {&b->opaque,&b->cutout,&b->ordered};
    for(unsigned i=0; i<3; ++i) {
        if(y[i]->bytes) return false;
        for(unsigned j=0; j<3; ++j) {
            uintptr_t p = (uintptr_t)x[j]->packets, q = (uintptr_t)y[i]->packets;
            if(p < q + y[i]->capacity && q < p + x[j]->capacity) return false;
        }
    }
    return true;
}

int dotr_sea_record(dotr_sea_pass_t *pass, const dotr_battle_fields_t *owner,
    uint32_t lease, const dotr_practice_model_draw_t *const actors[2],
    dotr_practice_model_work_t *work, const dotr_scene_model_frame_t *display,
    const dotr_scene_model_frame_t *scratch, dotr_sea_style_t style, float seconds) {
    if(!pass || !disjoint(display, scratch)) return -EINVAL;
    if(pass->phase != IDLE) return -EBUSY;
    const dotr_scene_surface_t *arena;
    int rc = dotr_battle_sea_begin(&pass->sea, owner, lease, work, display, style, seconds, &arena);
    if(rc < 0) return rc;
    if(rc) {
        pass->reflected = *scratch;
        pass->reflected.has_fog = false;
        rc = subjects(pass, actors, work, arena);
        if(rc) {
            pass->sea.ready = false;
            return rc;
        }
    }
    pass->phase = CAPTURED;
    return 0;
}

static int complete(const pvr_render_ticket_t *ticket) {
    pvr_render_stage_t stage;
    if(!ticket) return 0;
    if(pvr_render_ticket_get_stage(ticket, &stage) < 0) return device_error();
    return stage < PVR_RENDER_STAGE_COMPLETE ? -EAGAIN : 0;
}

static int allocate(dotr_sea_pass_t *pass) {
    if(pass->surface.vram) return 0;
    if(pass->generation == UINT64_MAX) return -EOVERFLOW;
    if(pvr_txr_surface_alloc(&pass->surface, WIDTH, STORAGE_HEIGHT, PVR_TXR_SURFACE_RGB565,
                             PVR_TXR_SURFACE_LINEAR, false) < 0) return device_error();
    if(sh4der_kos_image_bind(&pass->image, &pass->surface, WIDTH, HEIGHT,
                              PVR_FILTER_NEAREST, false, true) < 0 ||
       sh4der_kos_trail_bind(&pass->history, &pass->image, WIDTH, HEIGHT, ++pass->generation) < 0) {
        int rc = device_error();
        pvr_txr_surface_release(&pass->surface);
        return rc;
    }
    return 0;
}

static int submit(pvr_list_t list, const dotr_field_packet_buffer_t *span) {
    if(!span->bytes) return 0;
    if(pvr_list_begin(list) < 0) return device_error();
    int rc = pvr_prim(span->packets, span->bytes) < 0 ? device_error() : 0;
    if(pvr_list_finish() < 0 && !rc) rc = device_error();
    return rc;
}

static int render(dotr_sea_pass_t *pass) {
    int rc = allocate(pass);
    if(rc) return rc;
    if(pvr_check_ready() < 0) return -EAGAIN;
    if(pvr_wait_ready() < 0) return device_error();
    sh4der_kos_trail_invalidate(&pass->history);
    if(pvr_txr_surface_begin_render(&pass->surface, WIDTH, HEIGHT) < 0) return device_error();
    pass->phase = UNCERTAIN;
    pass->producer = (pvr_render_ticket_t){0};
    const dotr_scene_model_frame_t *f = &pass->reflected;
    if(f->has_fog)
        pvr_fog_vertex_color(f->fog_rgba[0]/255.f, f->fog_rgba[1]/255.f, f->fog_rgba[2]/255.f);
    const pvr_background_plane_t bg = {
        .depth = 0x1p-26f,
        .vertices = {{0,0,0x1p-26f,0x00397baau}, {2*WIDTH,0,0x1p-26f,0x00397baau},
                     {0,2*HEIGHT,0x1p-26f,0x00397baau}},
    };
    if(pvr_scene_set_background_plane(&bg) < 0) rc = device_error();
    if(!rc) rc = submit(PVR_LIST_OP_POLY, &f->opaque);
    if(!rc) rc = submit(PVR_LIST_PT_POLY, &f->cutout);
    if(!rc && dotr_pvr_enter_ordered_pass() < 0) rc = device_error();
    if(!rc) rc = submit(PVR_LIST_TR_POLY, &f->ordered);
    if(pvr_scene_finish_tracked(&pass->producer) < 0)
        return pass->failure = device_error();
    if(!pass->producer.id || !pass->producer.to_texture ||
       pass->producer.target != pass->surface.vram) return pass->failure = -EIO;
    pass->phase = SUBMITTED;
    if(!rc && sh4der_kos_trail_publish(&pass->history, &pass->producer, pass->generation) < 0)
        rc = device_error();
    return pass->failure = rc;
}

int dotr_sea_resolve(dotr_sea_pass_t *pass, const pvr_render_ticket_t *preceding,
                     dotr_scene_model_frame_t *display) {
    if(!pass || !display || pass->phase == IDLE || pass->phase == PUBLISHED) return -EINVAL;
    if(pass->failure) return pass->failure;
    if(pass->sea.corners) {
        if(pass->phase == CAPTURED) {
            int rc = complete(preceding);
            if(rc) return rc;
            rc = render(pass);
            if(rc) return rc;
        }
        int rc = complete(&pass->producer);
        if(rc) return rc;
    }
    sh4der_kos_frame_id_t id = {.render=pass->producer.id, .generation=pass->generation};
    int rc = dotr_battle_sea_finish(&pass->sea, display, &pass->history, id, NULL);
    if(!rc) pass->phase = PUBLISHED;
    return rc;
}

int dotr_sea_submit(dotr_sea_pass_t *pass, const dotr_world_span_t *additional,
                    const dotr_fade_color_t *fades, size_t count, unsigned blur,
                    pvr_render_ticket_t *ticket) {
    if(!pass || pass->phase != PUBLISHED || !ticket || count > 2 ||
       (count && !fades) || blur > 6) return -EINVAL;
    const dotr_scene_model_frame_t *f = &pass->sea.pending;
    const dotr_world_base_t base = {
        .opaque={f->opaque.packets, f->opaque.bytes},
        .cutout={f->cutout.packets, f->cutout.bytes},
    };
    dotr_world_span_t spans[DOTR_WORLD_LIST_COUNT] = {0};
    if(additional) memcpy(spans, additional, sizeof spans);
    if(spans[DOTR_WORLD_ORDERED_FIELD].bytes) return -EBUSY;
    spans[DOTR_WORLD_ORDERED_FIELD] = (dotr_world_span_t){f->ordered.packets, f->ordered.bytes};
    if(f->has_fog)
        pvr_fog_vertex_color(f->fog_rgba[0]/255.f, f->fog_rgba[1]/255.f, f->fog_rgba[2]/255.f);
    pvr_render_ticket_t reader = {0};
    int rc = dotr_native_world_submit_base(&base, spans, fades, count, blur, &reader);
    if(rc || reader.to_texture || reader.id <= pass->producer.id || reader.id <= pass->reader.id) {
        /* A failed display call need not tell us whether TA consumed a
         * sampling header. Never release on an older replay's ticket. */
        pass->phase = UNCERTAIN;
        return pass->failure = rc ? rc : -EPROTO;
    }
    pass->reader = reader;
    *ticket = reader;
    return 0;
}

int dotr_sea_retire(dotr_sea_pass_t *pass, const pvr_render_ticket_t *last_reader, bool close) {
    if(!pass) return -EINVAL;
    if(pass->phase == UNCERTAIN) return pass->failure;
    if(pass->phase == SUBMITTED) {
        int rc = complete(&pass->producer);
        if(rc) return rc;
    }
    if(!last_reader && pass->reader.id) last_reader = &pass->reader;
    if(last_reader) {
        if(pass->phase != PUBLISHED || last_reader->to_texture ||
           last_reader->id <= pass->producer.id || last_reader->id < pass->reader.id) return -ESTALE;
        int rc = complete(last_reader);
        if(rc) return rc;
    }
    pass->phase = IDLE;
    pass->failure = 0;
    pass->sea.ready = false;
    pass->producer = (pvr_render_ticket_t){0};
    pass->reader = (pvr_render_ticket_t){0};
    sh4der_kos_trail_invalidate(&pass->history);
    if(close && pass->surface.vram) pvr_txr_surface_release(&pass->surface);
    return 0;
}
