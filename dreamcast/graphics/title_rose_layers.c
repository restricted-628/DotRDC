#include "title_rose_layers.h"
#include "native_pvr.h"
#include <errno.h>
#include <string.h>

enum { CLOSED, READY, PREPARING, RENDERING, PINNED, DISPLAY, UNKNOWN };
#ifndef DOTR_CRYSTAL_SIZE
#define DOTR_CRYSTAL_SIZE 32
#endif
enum { SPRITE=DOTR_CRYSTAL_SIZE, W=SPRITE, H=SPRITE };
_Static_assert(SPRITE==32 || SPRITE==64,"title crystal RTT size");

static int error(void) { return errno ? -errno : -EIO; }

int dotr_rose_layers_open(dotr_rose_layers_t *o, const pvr_txr_surface_t *texture) {
    if (!o || !texture) return -EINVAL;
    if (o->state!=CLOSED) return -EBUSY;
    int status=dotr_rose_bind(&o->batch[0],texture);
    if (status<0) return status;
    o->batch[1].header=o->batch[0].header;
    o->state=READY;
    for (unsigned i=0;i<2;++i) {
        pvr_txr_surface_t *t=&o->sprites[i];
        if (pvr_txr_surface_alloc(t,SPRITE,SPRITE,PVR_TXR_SURFACE_ARGB1555,
                                  PVR_TXR_SURFACE_LINEAR,false)<0) {
            status=error();
            dotr_rose_layers_close(o);
            return status;
        }
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_ARGB1555|PVR_TXRFMT_NONTWIDDLED,
                         SPRITE,SPRITE,t->vram,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_ALWAYS;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.blend.src=PVR_BLEND_SRCALPHA;
        c.blend.dst=PVR_BLEND_INVSRCALPHA;
        pvr_poly_compile(&o->composite[i],&c);
    }
    return 0;
}

int dotr_rose_frame_capture(dotr_rose_frame_t *out) {
    if (!out) return -EINVAL;
    dotr_rose_frame_t frame={0};
    for (unsigned i=0; i<2; ++i) {
        int status=dotr_game_title_rose(i,&frame.slot[i]);
        if (status<0) return -ENOTSUP;
        if (status) frame.visible |= 1u<<i;
    }
    if (frame.visible && (!dotr_game_title_rose_camera(&frame.camera) || !dotr_game_title_rose_unlit()))
        return -ENOTSUP;
    *out=frame;
    return 0;
}

int dotr_rose_layers_prepare(dotr_rose_layers_t *o, const dotr_rose_pair_t *pair,
                             const dotr_rose_frame_t *frame) {
    if (!o || !pair || !pair->ready || !frame || frame->visible>3) return -EINVAL;
    if (o->state!=READY) return -EBUSY;
    o->prepared=false;
    o->visible=o->pending=0;
    o->failure=0;
    for (unsigned i=0; i<2; ++i) {
        if (!(frame->visible & (1u<<i))) continue;
        unsigned bit=1u<<i;
        dotr_rose_batch_t next;
        int status=dotr_rose_prepare_inner(pair,i,&frame->slot[i],&frame->camera,&next);
        if (status<0) {o->failure=status; return status;}
        /* Reproject the full 640x448 inner pass into the menu footprint.
         * Keep half-pixel centers and all original additive layers. */
        for(unsigned j=0;j<14;++j) {
            next.vertices[j].x *= W/640.0f;
            next.vertices[j].y *= H/448.0f;
        }
        o->visible|=bit;
        if ((o->valid&bit) && !memcmp(next.vertices,o->batch[i].vertices,sizeof(next.vertices))) continue;
        memcpy(o->batch[i].vertices,next.vertices,sizeof(next.vertices));
        o->valid&=~bit;
        o->pending|=bit;
    }
    o->prepared=true;
    if (o->pending) o->state=PREPARING;
    return 0;
}

static int issue(dotr_rose_layers_t *o) {
    if (pvr_check_ready()<0) return -EAGAIN;
    const pvr_txr_surface_t *target=&o->sprites[o->active];
    /* Transparent clear; any lit crystal fragment contributes alpha. */
    if (pvr_txr_surface_begin_render_format(target,W,H,1)<0) return error();
    /* Black and far depth belong only to this offscreen pass. */
    const pvr_background_plane_t bg={.depth=0.00001f,
        .vertices={{0,0,0.00001f,0},{2*W,0,0.00001f,0},{0,2*H,0.00001f,0}}};
    o->state=UNKNOWN;
    int failure=pvr_scene_set_background_plane(&bg)<0 ? error() : 0;
    if (dotr_pvr_enter_ordered_pass()<0) return error();
    if (!failure && pvr_list_begin(PVR_LIST_TR_POLY)<0) failure=error();
    if (!failure) {
        failure=dotr_rose_submit(&o->batch[o->active]);
        if (pvr_list_finish()<0 && !failure) failure=error();
    }
    pvr_render_ticket_t ticket={0};
    if (pvr_scene_finish_tracked(&ticket)<0) return error();
    if (!ticket.id || !ticket.to_texture || ticket.target!=target->vram ||
        ticket.width!=W || ticket.height!=H || ticket.stride!=W) return -EIO;
    o->ticket=ticket;
    o->state=RENDERING;
    o->failure=failure;
    return -EAGAIN;
}

static int complete(const pvr_render_ticket_t *ticket) {
    pvr_render_stage_t stage;
    if (pvr_render_ticket_get_stage(ticket,&stage)<0) return error();
    return stage>=PVR_RENDER_STAGE_COMPLETE ? 0 : -EAGAIN;
}

int dotr_rose_layers_poll(dotr_rose_layers_t *o) {
    if (!o) return -EINVAL;
    if (o->state==READY) return o->failure;
    if (o->state==RENDERING) {
        int status=complete(&o->ticket);
        if (status<0) return status;
        if (o->failure) {o->state=READY; return o->failure;}
        unsigned bit=1u<<o->active;
        o->valid|=bit;
        o->pending&=~bit;
        o->state=o->pending ? PREPARING : READY;
        if (!o->pending) return 0;
    }
    if (o->state!=PREPARING) return -EBUSY;
    o->active=(o->pending&1) ? 0 : 1;
    return issue(o);
}

int dotr_rose_layers_pin(dotr_rose_layers_t *o,unsigned alpha) {
    if (!o || alpha>128) return -EINVAL;
    if (o->state!=READY || !o->prepared || o->failure || (o->visible&~o->valid)) return -EBUSY;
    o->state=PINNED;
    o->alpha=alpha;
    return 0;
}

int dotr_rose_layers_emit(void *ctx,unsigned selected) {
    dotr_rose_layers_t *o=ctx;
    if (!o || selected>=4) return -EINVAL;
    if (o->state!=PINNED) return -EBUSY;
    for (unsigned side=0;side<2;++side) {
        if (!(o->visible&(1u<<side))) continue;
        struct {pvr_poly_hdr_t header; pvr_vertex_t vertices[4];} quad;
        quad.header=o->composite[side];
        uint32_t tint=(((o->alpha*255u+64)>>7)<<24)|0xffffff;
        unsigned x=side?459:149, y=56+112*selected;
        for (unsigned j=0;j<4;++j)
            quad.vertices[j]=(pvr_vertex_t){.flags=j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                .x=x+((j&1)?32:0),.y=y+((j&2)?32:0),.z=0xfffff8*0x1p-24f,
                .u=(j&1)?1:0,.v=(j&2)?1:0,.argb=tint};
        if (pvr_prim(&quad,sizeof(quad))<0) return error();
    }
    return 0;
}

int dotr_rose_layers_submitted(dotr_rose_layers_t *o,const pvr_render_ticket_t *ticket) {
    if (!o || !ticket || !ticket->id || ticket->to_texture || ticket->target) return -EINVAL;
    if (o->state!=PINNED) return -EBUSY;
    o->ticket=*ticket;
    o->state=DISPLAY;
    return 0;
}

int dotr_rose_layers_retire(dotr_rose_layers_t *o) {
    if (!o || o->state!=DISPLAY) return -EINVAL;
    int status=complete(&o->ticket);
    if (!status) o->state=READY;
    return status;
}

int dotr_rose_layers_close(dotr_rose_layers_t *o) {
    if (!o) return -EINVAL;
    if (o->state==CLOSED) return 0;
    if (o->state==DISPLAY || o->state==RENDERING) {
        int status=complete(&o->ticket);
        if (status<0) return status;
    } else if (o->state!=READY && o->state!=PREPARING) return -EBUSY;
    for (unsigned i=0;i<2;++i)
        if (o->sprites[i].vram) pvr_txr_surface_release(&o->sprites[i]);
    *o=(dotr_rose_layers_t){0};
    return 0;
}
