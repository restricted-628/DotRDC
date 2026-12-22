#include "campaign_map_present.h"
#include "campaign_map_fade.h"
#include "campaign_face_draw.h"
#include "dreamcast/campaign_map_script.h"
#include "ready_texture_read.h"
#include "model_digest.h"
#include <dc/cdrom.h>
#include <stdlib.h>

typedef struct {
    unsigned x, y, h;
    dotr_model_extent_t range;
} map_tile_t;
#include "campaign_map_events.inc"
#include "campaign_map_faces.inc"

enum { FACES=22, TILES=sizeof tiles/sizeof *tiles, COVERAGE=(8462+5)*32 };
/* Only slot 30 uses the map silhouette. The rival has its own preview.
 * Keep two adjacent views for the actor writer, which packs both as one.
 * Give the other silhouette's space to the field before camera trimming.
 * The presenter still enforces the original combined TA submission cap. */
enum {
    MAP_SCRATCH = 1024 * 1024 + 3 * COVERAGE,
    MAP_UI = 112 * 1024,
    MAP_SORTED = MAP_SCRATCH - 2 * COVERAGE - MAP_UI - DOTR_MAP_OPAQUE_BYTES
                 - DOTR_MAP_ORDERED_BYTES - DOTR_MAP_CUTOUT_BYTES,
    FIRST_COVERAGE = (COVERAGE / 2) & ~31
};
_Static_assert(MAP_SORTED >= 72 * 1024 && !(MAP_SORTED & 31), "map actor packet space");
_Static_assert(sizeof map_faces/sizeof *map_faces == 4*FACES, "four bands per portrait");

typedef struct {
    pvr_txr_surface_t surface;
    unsigned refs, bands;
} image_t;

typedef struct {
    dotr_campaign_map_frame_t rival;
    dotr_campaign_face_part_t parts[128];
    size_t count;
    uint32_t faces;
    /* Header positions are offsets into just the pending UI scratch.
     * No pointer to scratch is dereferenced by a submitted replay. */
    struct { unsigned index, offset; } patches[96];
    unsigned draws, filled;
    bool captured, done;
} frame_t;

typedef struct {
    int listener;
    uint32_t observed;
    dotr_vram_read_t read;
    image_t face[FACES], tile[TILES];
    dotr_campaign_face_binding_t bindings[FACES];
    frame_t frames[DOTR_MAP_BANKS];
    dotr_practice_model_work_t work;
    void *math, *packets, *preview;
    bool entered;
} route_t;
static route_t *route;

static uint32_t medium(void) {
    return __atomic_load_n(&route->observed,__ATOMIC_ACQUIRE)+1;
}

static void changed(const cdrom_media_event_t *event, void *context) {
    route_t *r=context;
    __atomic_store_n(&r->observed,event->current.sequence,__ATOMIC_RELEASE);
}

static int measure(void *user, int id, unsigned *width, unsigned *height) {
    const dotr_map_layer_sink_t *s=user;
    dotr_map_layout_t *p=&s->panel->owner->layout;
    int rc=dotr_map_measure(p,id);
    if(rc<0) return rc;
    *width=rc;
    *height=(p->line+1)*22;
    return 0;
}

static int name(void *user, unsigned id, int x, int y) {
    const dotr_map_layer_sink_t *s=user;
    dotr_map_hud_t *hud=s->panel->owner;
    int width=dotr_map_measure(&hud->layout,id);
    if(width<0) return width;
    dotr_map_text_t text={.kind=DOTR_MAP_MESSAGE,.value=id,.x=x,.y=y,
        .color={128,128,128,128},.scale_x=id>=195 && id<=217 && width>324 ? 324.f/width : 1,
        .scale_y=1};
    return dotr_map_text_append(&hud->layout,&hud->font,s->panel->view.materials,&text,s->ordered);
}

static unsigned gain(unsigned level) {
    return level>=128 ? 255 : (level*255+64)>>7;
}

static int page(void *user, const dotr_campaign_dialogue_frame_t *f) {
    const dotr_map_layer_sink_t *s=user;
    dotr_map_hud_t *hud=s->panel->owner;
    const dotr_map_layout_t *layout=&hud->layout;
    if(layout->measured!=f->message) return -ESTALE;
    dotr_field_packet_buffer_t *ui=s->ordered;
    size_t used=ui->bytes;
    for(unsigned q=0;q<f->count;++q) {
        const dotr_campaign_dialogue_quad_t *r=f->quads+q;
        int pen=0,row=0,width=0;
        /* Opacity is a plane across the entire source rectangle. Do not
         * restart the horizontal reveal at each character. */
        for(unsigned k=0;k<layout->count;++k) {
            unsigned word=layout->words[k];
            if(word==0xffff) { row+=22; pen=0; continue; }
            if(row<r->first_row || row>=r->first_row+r->rows) continue;
            unsigned id=word&8191, step=word&8192 ? 12 : 22;
            if(!layout->width || pen+(int)step>layout->width) return -EBADMSG;
            if(used>ui->capacity || ui->capacity-used<(width ? 128u : 160u)) return -ENOSPC;
            uint8_t *out=(uint8_t *)ui->packets+used;
            if(!width) {
                width=layout->width;
                memcpy(out,&hud->font.ink[1],32);
                used+=32;
                out+=32;
            }
            for(unsigned j=0;j<4;++j) {
                int dx=(j&1) ? step : 0, dy=(j&2) ? 22 : 0;
                int x=pen+dx, y=row+dy-r->first_row;
                const uint8_t *a=r->opacity;
                int top=a[0]*(width-x)+a[1]*x, bottom=a[2]*(width-x)+a[3]*x;
                unsigned level=(top*(r->rows-y)+bottom*y)/(width*r->rows);
                pvr_vertex_t v={.flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=r->x+x,.y=r->y+16+y,.z=1.f,.argb=(gain(level)<<24)|0xffffffu,
                    .u=(id%21*24+dx)/512.f,.v=(id/21*24+dy)/512.f};
                memcpy(out+32*j,&v,32);
            }
            used+=128;
            pen+=step;
        }
    }
    ui->bytes=used;
    return 0;
}

static int quad(void *user, const dotr_campaign_ui_quad_t *q) {
    const dotr_map_layer_sink_t *s=user;
    return dotr_campaign_map_quad_append(&s->panel->writer,q);
}

static int picture(void *user, const dotr_campaign_ui_quad_t *q) {
    if(q->texture==DOTR_CAMPAIGN_UI_SOLID) return quad(user,q);
    const dotr_map_layer_sink_t *s=user;
    frame_t *f=route->frames+s->index;
    const dotr_campaign_ui_corner_t *a=q->corners;
    if(q->texture>=24 || a[1].u<=a[0].u || a[2].v<=a[0].v ||
       a[2].x!=a[0].x || a[1].y!=a[0].y || a[3].x!=a[1].x || a[3].y!=a[2].y)
        return -EBADMSG;
    const int width=a[1].x-a[0].x, height=a[2].y-a[0].y;
    if(width<=0 || height<=0) return 0;
    dotr_field_packet_buffer_t *ui=s->ordered;
    for(unsigned i=starts[q->texture];i<starts[q->texture+1];++i) {
        const map_tile_t *t=tiles+i;
        int x=a[0].x+(int)t->x,y=a[0].y+(int)t->y;
        if(x>=640 || y>=448 || x+128<=0 || y+(int)t->h<=0) continue;
        if(ui->bytes>ui->capacity || ui->capacity-ui->bytes<160 ||
           f->draws>=sizeof f->patches/sizeof *f->patches) return -ENOSPC;
        f->patches[f->draws++]=(typeof(*f->patches)){i,ui->bytes};
        ++route->tile[i].refs;
        uint8_t *out=(uint8_t *)ui->packets+ui->bytes;
        for(unsigned j=0;j<4;++j) {
            int dx=(j&1) ? 128 : 0, dy=(j&2) ? t->h : 0;
            float v=((int)t->y+dy)/(float)(int)height;
            const dotr_campaign_ui_corner_t *c=&a[j&1];
            #define CHANNEL(k) gain(c->k+(c[2].k-c->k)*v)
            pvr_vertex_t vertex={.flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=x+dx,.y=y+dy+16,.z=(int)(q->depth+1)*0x1p-24f,.u=j&1,.v=j>>1,
                .argb=CHANNEL(a)<<24|CHANNEL(r)<<16|CHANNEL(g)<<8|CHANNEL(b)};
            #undef CHANNEL
            memcpy(out+32*(j+1),&vertex,32);
        }
        ui->bytes+=160;
    }
    return 0;
}

static int event(const dotr_map_layer_sink_t *s, int id) {
    const dotr_map_script_t script={.ui={picture,(void *)s}};
    return dotr_map_script_pictures(&script,id);
}

static int dialogue(const dotr_map_layer_sink_t *s) {
    const dotr_map_script_t script={.ui={quad,(void *)s},.name=name,.measure=measure,.page=page};
    return dotr_map_script_dialogue(&script);
}

static int opponent(const dotr_map_layer_sink_t *s, const dotr_map_opponent_t *o) {
    dotr_campaign_map_frame_t *f=&route->frames[s->index].rival;
    if(f->leader.captured) return -EALREADY;
    /* Only the pending rival uses this scratch. Keep it until its private
     * render completes; retained frames only need the resolved surface. */
    if(!route->preview) route->preview=aligned_alloc(32,2*COVERAGE);
    if(!route->preview) return -ENOMEM;
    uint8_t *base=route->preview;
    f->scene.opaque=(dotr_field_packet_buffer_t){base,COVERAGE,0};
    f->sorted=(dotr_field_packet_buffer_t){base+COVERAGE,128*1024,0};
    f->leader.ordered=(dotr_field_packet_buffer_t){base+COVERAGE+128*1024,64*1024,0};
    f->scene.cutout=(dotr_field_packet_buffer_t){base+COVERAGE+192*1024,COVERAGE-192*1024,0};
    int rc=dotr_actor_capture_rival(&f->leader,medium(),&route->work,f->scene.fog_rgba,
                                    &f->scene.opaque,&f->scene.cutout,&f->sorted);
    if(rc) return rc;
    f->scene.has_fog=true;
    f->scene.ordered=f->leader.ordered;
    return dotr_map_rival_prepare(f,o,s->ordered);
}

static int reserve_face(void *context, unsigned id) {
    frame_t *f=context;
    if(id>=FACES) return -ERANGE;
    if(!(f->faces & (1u<<id))) {
        f->faces|=1u<<id;
        ++route->face[id].refs;
    }
    return 0;
}

static int poll_face(unsigned id) {
    image_t *im=route->face+id;
    if(im->bands==4) return 0;
    if(!im->surface.vram && pvr_txr_surface_alloc(&im->surface,256,256,
        PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    const dotr_model_extent_t *range=&map_faces[4*id+im->bands];
#ifdef DOTR_SCENE_BANKS
    int rc=dotr_ready_texture_whole(&route->read,"/cd/UI/MAPFACE.PVR",FACES*131072,
        range,&im->surface,32768*im->bands);
#else
    int rc=dotr_ready_texture_band(&route->read,"/cd/UI/MAPFACE.PVR",FACES*131072,
        range,&im->surface,32768*im->bands,im->bands<3 ? range+1 : NULL);
#endif
    if(rc) return rc;
    if(++im->bands<4) return -EAGAIN;
    return dotr_campaign_face_bind(&route->bindings[id],id,&im->surface);
}

static int poll_tile(unsigned id, uint8_t *dst) {
    image_t *im=route->tile+id;
    const map_tile_t *tile=tiles+id;
    if(!im->surface.vram && pvr_txr_surface_alloc(&im->surface,128,tile->h,
        PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    if(!im->bands) {
        int rc=dotr_ready_texture_step(&route->read,"/cd/UI/MAPEVENT.PVR",EVENT_BYTES,
                                       &tile->range,&im->surface,0);
        if(rc) return rc;
        im->bands=1;
    }
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(&im->surface),
                     128,tile->h,im->surface.vram,PVR_FILTER_NONE);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.txr.uv_clamp=PVR_UVCLAMP_UV;
    c.txr.env=PVR_TXRENV_MODULATEALPHA;
    pvr_poly_compile((pvr_poly_hdr_t *)dst,&c);
    return 0;
}

static int finish(const dotr_map_layer_sink_t *s, const pvr_render_ticket_t *prior) {
    frame_t *f=&route->frames[s->index];
    if(f->done) return 0;
    if(!f->captured) {
        int rc=dotr_campaign_face_capture(f->parts,sizeof f->parts/sizeof *f->parts,
                                           &f->count,reserve_face,f);
        if(rc) return rc==-EAGAIN ? -EBUSY : rc;
        f->captured=true;
    }
    int rc=dotr_map_rival_finish(&f->rival,prior);
    if(rc) return rc;
    while(f->filled<f->draws) {
        unsigned i=f->filled;
        rc=poll_tile(f->patches[i].index,(uint8_t *)s->ordered->packets+f->patches[i].offset);
        if(rc) return rc;
        ++f->filled;
    }
    for(unsigned i=0;i<FACES;++i) {
        if(!(f->faces & (1u<<i))) continue;
        rc=poll_face(i);
        if(rc) return rc;
    }
    rc=dotr_campaign_face_append_set(f->parts,f->count,route->bindings,0,FACES,s->ordered);
    if(!rc) f->done=true;
    return rc;
}

static int activate(unsigned i) {
    return route->frames[i].done ? 0 : -ESTALE;
}

static void release_image(image_t *im) {
    if(--im->refs) return;
    if(im->surface.vram) pvr_txr_surface_release(&im->surface);
    *im=(image_t){0};
}

static int retire(unsigned i) {
    frame_t *f=&route->frames[i];
    if(!f->done) {
        int drain=dotr_ready_texture_drain(&route->read);
        if(drain) return drain;
    }
    int rc=dotr_campaign_crop_retire(&f->rival);
    if(!rc) rc=dotr_practice_actor_frame_retire(&f->rival.leader);
    if(rc) return rc;
    for(unsigned j=0;j<f->draws;++j) release_image(&route->tile[f->patches[j].index]);
    for(unsigned j=0;j<FACES;++j)
        if(f->faces & (1u<<j)) release_image(&route->face[j]);
    memset(f,0,sizeof *f);
    return 0;
}

static int close_layers(void) {
    if(!route) return 0;
    int rc=dotr_ready_texture_drain(&route->read);
    if(rc) return rc;
    if(route->listener>=0 && cdrom_media_event_handler_remove(route->listener)<0)
        return errno ? -errno : -EIO;
    free(route->math);
    free(route->packets);
    free(route->preview);
    free(route);
    route=NULL;
    return 0;
}

typedef struct {
    _Alignas(32) retained_sample_t samples[DOTR_BOARD_SAMPLES];
    _Alignas(32) dotr_model_material_t materials[256];
    _Alignas(32) dotr_model_motion_tracks_t tracks[2*DOTR_ACTOR_MAX_NODES];
    _Alignas(32) dotr_model_pose_t pose[DOTR_ACTOR_MAX_NODES];
    _Alignas(32) dotr_model_point_joint_t joints[DOTR_ACTOR_MAX_JOINTS];
    _Alignas(32) dotr_model_vertex_t vertices[DOTR_WORLD_VERTICES];
    _Alignas(32) bool accepted[DOTR_WORLD_VERTICES];
} workspace_t;

static int start(void) {
    route=aligned_alloc(32,(sizeof *route+31u)&~31u);
    if(!route) return -ENOMEM;
    memset(route,0,sizeof *route);
    route->listener=cdrom_media_event_handler_add(changed,route);
    if(route->listener<0) return errno ? -errno : -EIO;
    workspace_t *w=aligned_alloc(32,sizeof *w);
    route->math=w;
    route->packets=aligned_alloc(32,MAP_SCRATCH);
    if(!w || !route->packets) return -ENOMEM;
    route->work=(dotr_practice_model_work_t){
        .samples=w->samples,.sample_capacity=DOTR_BOARD_SAMPLES,
        .materials=w->materials,.material_capacity=256,
        .tracks=w->tracks,.track_capacity=2*DOTR_ACTOR_MAX_NODES,
        .project={.pose=w->pose,.pose_capacity=DOTR_ACTOR_MAX_NODES,
            .joint_storage=(void *)w->joints,.joint_bytes=sizeof w->joints,
            .vertices=w->vertices,.accepted=w->accepted,.vertex_capacity=DOTR_WORLD_VERTICES}};
    return 0;
}

int dotr_map_route_enter(void) {
    if(route && route->entered) return -EBUSY;
    /* Drain the outgoing world before allocating another model workspace. */
    if(!route) {
        int rc=dotr_native_world_switch(NULL);
        if(rc) return rc;
        rc=start();
        if(rc) { close_layers(); return rc; }
    }
    dotr_map_presenter_t host={
        .medium=medium,.verify=dotr_model_sha256,.work=&route->work,
        .layers={event,dialogue,opponent,finish,activate,retire,close_layers}};
    dotr_practice_frame_buffers_t *s=&host.scratch;
    dotr_practice_frame_buffer_t *span[]={
        &s->lists[DOTR_WORLD_OPAQUE],&s->lists[DOTR_WORLD_SORTED_WORLD],
        &s->lists[DOTR_WORLD_ORDERED_FIELD],&s->lists[DOTR_WORLD_CUTOUT],
        &s->lists[DOTR_WORLD_ORDERED_UI],&s->actor_coverage[0],&s->actor_coverage[1],&s->tint};
    const unsigned sizes[]={DOTR_MAP_OPAQUE_BYTES,MAP_SORTED,DOTR_MAP_ORDERED_BYTES,
        DOTR_MAP_CUTOUT_BYTES,MAP_UI,FIRST_COVERAGE,COVERAGE-FIRST_COVERAGE,COVERAGE};
    _Static_assert(sizeof sizes/sizeof *sizes == sizeof span/sizeof *span, "map packet spans");
    uint8_t *next=route->packets;
    for(unsigned i=0;i<sizeof sizes/sizeof *sizes;++i) {
        *span[i]=(dotr_practice_frame_buffer_t){next,sizes[i]};
        next+=sizes[i];
    }
    int rc=dotr_map_present_enter(&host);
    if(!rc) route->entered=true;
    else if(rc!=-EAGAIN) close_layers();
    return rc;
}

int dotr_map_route_active(void) {
    return route && route->entered;
}

int dotr_map_route_leave(void) {
    return route ? dotr_native_world_switch(NULL) : 0;
}
