#include "campaign_map_fade.h"
#include <errno.h>
#include <string.h>

/* A black-backed RGB565 silhouette cannot encode holes, overlapping alpha
 * or subtraction. Resolve the affected rectangle with the actual map
 * underneath, then cross-fade it over the map-only packet prefixes. */
enum { OP, PT, ORDERED, SORTED, LISTS };
static const pvr_list_t lists[LISTS] = {
    PVR_LIST_OP_POLY, PVR_LIST_PT_POLY, PVR_LIST_TR_POLY, PVR_LIST_TR_POLY
};

static dotr_field_packet_buffer_t *span(dotr_campaign_map_frame_t *f, unsigned i) {
    switch(i) {
        case OP: return &f->scene.opaque;
        case PT: return &f->scene.cutout;
        case ORDERED: return &f->scene.ordered;
        default: return &f->sorted;
    }
}

static int device_error(void) {
    return errno ? -errno : -EIO;
}

static unsigned dimension(unsigned n) {
    unsigned d = 8;
    while(d < n) d *= 2;
    return d;
}

static bool vertex(uint32_t flags) {
    return flags == PVR_CMD_VERTEX || flags == PVR_CMD_VERTEX_EOL;
}

static void restore(dotr_campaign_map_frame_t *f) {
    for(unsigned i=0; i<LISTS; ++i)
        span(f,i)->bytes = f->crop.prefix[i];
}

int dotr_campaign_crop_prepare(dotr_campaign_map_frame_t *f, const size_t prefix[4]) {
    dotr_campaign_crop_t *crop = &f->crop;
    float left=640, top=464, right=0, bottom=16;
    if(!f->leader.mixed_fade || f->leader.mixed_fade >= 128) return -EINVAL;
    for(unsigned i=0; i<LISTS; ++i) {
        const dotr_field_packet_buffer_t *s = span(f,i);
        if(!s->packets || s->bytes > s->capacity || prefix[i] > s->bytes ||
           (((uintptr_t)s->packets | s->bytes | prefix[i]) & 31u)) return -EINVAL;
        crop->prefix[i] = prefix[i];
        bool invert = false;
        for(size_t at=prefix[i]; at<s->bytes; at+=32) {
            const uint8_t *packet = (const uint8_t *)s->packets + at;
            pvr_vertex_t v;
            memcpy(&v, packet, 32);
            if(!vertex(v.flags)) {
                /* The two destination inversions cancel outside the actual
                 * subtractive body. Their fullscreen quads don't size it. */
                pvr_poly_hdr_t h;
                memcpy(&h, packet, 32);
                invert = i == ORDERED && h.m2.blend_src == PVR_BLEND_INVDESTCOLOR &&
                         h.m2.blend_dst == PVR_BLEND_ZERO;
                continue;
            }
            if(invert) continue;
            if(!__builtin_isfinite(v.x) || !__builtin_isfinite(v.y)) return -ERANGE;
            if(v.x < left) left=v.x;
            if(v.x > right) right=v.x;
            if(v.y < top) top=v.y;
            if(v.y > bottom) bottom=v.y;
        }
    }
    if(left >= right || top >= bottom || left >= 640 || right <= 0 || top >= 464 || bottom <= 16) {
        restore(f);
        return 0;
    }
    if(f->scene.ordered.capacity - prefix[ORDERED] < 5*32) return -ENOSPC;
    crop->x = left < 0 ? 0 : (unsigned)left;
    crop->y = top < 16 ? 16 : (unsigned)top;
    crop->width = (right >= 639 ? 640 : (unsigned)right+1) - crop->x;
    crop->height = (bottom >= 463 ? 464 : (unsigned)bottom+1) - crop->y;
    if(pvr_txr_surface_alloc(&crop->target, dimension(crop->width), dimension(crop->height),
                             PVR_TXR_SURFACE_RGB565, PVR_TXR_SURFACE_LINEAR, false) < 0)
        return device_error();
    return 0;
}

/* Skip strips wholly beyond one crop edge, retaining the last material
 * until a strip using it survives. Never translate the retained bank in
 * place. SQ and the SDK's deferred list path both consume each batch. */
static int send_crop(const dotr_field_packet_buffer_t *s, const dotr_campaign_crop_t *crop) {
    const uint8_t *src = s->packets, *header = NULL;
    _Alignas(32) pvr_vertex_t batch[16];
    unsigned used = 0;
    bool active = false;
    for(size_t at=0; at<s->bytes;) {
        pvr_vertex_t v;
        memcpy(&v, src+at, 32);
        if(!vertex(v.flags)) {
            header = src+at;
            at += 32;
            continue;
        }
        if(!header && !active) return -EBADMSG;
        size_t begin = at;
        unsigned outside = 15;
        for(;;) {
            outside &= (v.x < (int)crop->x) | ((v.x > (int)crop->x+(int)crop->width)<<1) |
                       ((v.y < (int)crop->y)<<2) | ((v.y > (int)crop->y+(int)crop->height)<<3);
            at += 32;
            if(v.flags == PVR_CMD_VERTEX_EOL) break;
            if(at == s->bytes) return -EBADMSG;
            memcpy(&v, src+at, 32);
            if(!vertex(v.flags)) return -EBADMSG;
        }
        if(outside) continue;
        if(header) {
            memcpy(&batch[used++], header, 32);
            header = NULL;
            active = true;
        }
        for(; begin<at; begin+=32) {
            if(used == 16) {
                if(pvr_prim(batch, sizeof batch) < 0) return device_error();
                used = 0;
            }
            memcpy(&batch[used], src+begin, 32);
            batch[used].x -= (int)crop->x;
            batch[used].y -= (int)crop->y;
            ++used;
        }
        if(used == 16) {
            if(pvr_prim(batch, sizeof batch) < 0) return device_error();
            used = 0;
        }
    }
    return used && pvr_prim(batch, used*32) < 0 ? device_error() : 0;
}

static int submit(dotr_campaign_map_frame_t *f, const dotr_battle_fields_t *fields,
                  const pvr_render_ticket_t *previous) {
    dotr_campaign_crop_t *c = &f->crop;
    if(previous && pvr_render_ticket_wait(previous, PVR_RENDER_STAGE_COMPLETE, 100) < 0)
        return device_error();
    if(pvr_wait_ready() < 0) return device_error();
    /* The rival preview has no field and uses standalone model textures. */
    int rc = fields ? dotr_battle_fields_activate(fields, f->lease) : 0;
    if(rc) return rc;
    if(pvr_txr_surface_begin_render(&c->target, c->width, c->height) < 0) return device_error();
    c->uncertain = true;
    if(f->scene.has_fog) {
        const uint8_t *fog = f->scene.fog_rgba;
        pvr_fog_vertex_color(fog[0]/255.f, fog[1]/255.f, fog[2]/255.f);
    }
    /* Same four tile-major passes as the display, with no UI in the crop. */
    for(unsigned i=0; i<LISTS && !rc; ++i) {
        if(i >= ORDERED && pvr_scene_next_pass() < 0) { rc=device_error(); break; }
        const dotr_field_packet_buffer_t *s = span(f,i);
        if(!s->bytes) continue;
        if(pvr_list_begin(lists[i]) < 0) { rc=device_error(); break; }
        rc = send_crop(s,c);
        if(pvr_list_finish() < 0 && !rc) rc=device_error();
    }
    if(!rc && pvr_scene_next_pass() < 0) rc=device_error();
    if(pvr_scene_finish_tracked(&c->ticket) < 0) return -EIO;
    if(!c->ticket.id || !c->ticket.to_texture || c->ticket.target != c->target.vram ||
       c->ticket.width != c->width || c->ticket.height != c->height ||
       c->ticket.stride != c->target.width) return -EIO;
    c->submitted = true;
    c->uncertain = false;
    return rc == -EAGAIN ? -EIO : rc;
}

static int poll(dotr_campaign_crop_t *c) {
    if(c->uncertain) return -EIO;
    if(!c->submitted) return 0;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(&c->ticket, &stage) < 0) return device_error();
    return stage < PVR_RENDER_STAGE_COMPLETE ? -EAGAIN : 0;
}

static int resolve(dotr_campaign_map_frame_t *f, const dotr_battle_fields_t *fields,
                   const pvr_render_ticket_t *previous) {
    dotr_campaign_crop_t *c = &f->crop;
    if(!c->target.vram) return 0;
    if(!c->submitted && !c->uncertain) {
        int rc = submit(f, fields, previous);
        if(rc) return rc;
    }
    return poll(c);
}

static void composite(const dotr_campaign_crop_t *c, uint8_t *out, int x, int y,
                      unsigned opacity, unsigned depth) {
    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, PVR_LIST_TR_POLY, pvr_txr_surface_pvr_format(&c->target),
                     c->target.width, c->target.height, c->target.vram, PVR_FILTER_NONE);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.fog_type = PVR_FOG_DISABLE;
    context.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    context.depth.write = PVR_DEPTHWRITE_DISABLE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    context.txr.uv_clamp = PVR_UVCLAMP_UV;
    context.blend.src = PVR_BLEND_SRCALPHA;
    context.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile((pvr_poly_hdr_t *)out, &context);
    const unsigned alpha = (opacity*255u + 64u) >> 7;
    for(unsigned i=0; i<4; ++i) {
        unsigned dx = i&1 ? c->width : 0, dy = i&2 ? c->height : 0;
        pvr_vertex_t v = {
            .flags = i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = x+(int)dx, .y = y+(int)dy, .z = (int)(depth+1u)*0x1p-24f,
            .u = (float)(int)dx/(int)c->target.width, .v = (float)(int)dy/(int)c->target.height,
            .argb = (alpha<<24) | 0xffffffu,
        };
        memcpy(out+32*(i+1), &v, 32);
    }
}

int dotr_campaign_crop_finish(dotr_campaign_map_frame_t *f, const dotr_battle_fields_t *fields,
                              const pvr_render_ticket_t *previous) {
    if(!f->crop.target.vram) return 0;
    int rc = resolve(f, fields, previous);
    if(rc) return rc;
    restore(f);
    dotr_field_packet_buffer_t *dst = &f->scene.ordered;
    composite(&f->crop, (uint8_t *)dst->packets + dst->bytes,
              f->crop.x, f->crop.y, f->leader.mixed_fade, 0xfffff6);
    dst->bytes += 160;
    return 0;
}

/* Scale after homogeneous projection. Preserve the original 448-line
 * center crop, but render only the panel-sized destination, not 640x448.
 * The source clears the separate enemy render frame to black. */
int dotr_map_rival_prepare(dotr_campaign_map_frame_t *f, const dotr_map_opponent_t *o,
                           dotr_field_packet_buffer_t *ui) {
    if(!o->crop_width || o->width<=0 || o->height<=0 || o->width>640 || o->height>448 ||
       o->alpha>128 || f->crop.target.vram) return -EINVAL;
    if(ui->bytes>ui->capacity || ui->capacity-ui->bytes<160) return -ENOSPC;
    dotr_campaign_crop_t *c=&f->crop;
    c->width=o->width;
    c->height=o->height;
    const float sx=(float)o->width/o->crop_width, sy=(float)o->height/448;
    for(unsigned i=0; i<LISTS; ++i) {
        dotr_field_packet_buffer_t *s=span(f,i);
        if((s->bytes&31) || s->bytes>s->capacity) return -EBADMSG;
        for(size_t at=0; at<s->bytes; at+=32) {
            uint8_t *packet=(uint8_t *)s->packets+at;
            pvr_vertex_t v;
            memcpy(&v,packet,32);
            if(!vertex(v.flags)) continue;
            v.x=(v.x-o->crop_left)*sx;
            v.y=(v.y-16)*sy;
            memcpy(packet,&v,32);
        }
    }
    if(pvr_txr_surface_alloc(&c->target,dimension(c->width),dimension(c->height),
                             PVR_TXR_SURFACE_RGB565,PVR_TXR_SURFACE_LINEAR,false)<0)
        return device_error();
    composite(c,(uint8_t *)ui->packets+ui->bytes,o->x,o->y+16,o->alpha,0xfffffa);
    ui->bytes+=160;
    return 0;
}

int dotr_map_rival_finish(dotr_campaign_map_frame_t *f, const pvr_render_ticket_t *previous) {
    return resolve(f,NULL,previous);
}

int dotr_campaign_crop_retire(dotr_campaign_map_frame_t *f) {
    int rc = poll(&f->crop);
    if(rc) return rc;
    if(f->crop.target.vram) pvr_txr_surface_release(&f->crop.target);
    f->crop = (dotr_campaign_crop_t){0};
    return 0;
}
