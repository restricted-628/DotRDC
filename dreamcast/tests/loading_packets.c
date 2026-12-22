/* Real loading owner and sprite writer, controlled PVR and allocator. */
#include "../graphics/loading_draw.c"
#include "../graphics/loading_room.c"

volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static loading_room_t backing;
static unsigned images, cells;
static dotr_loading_frame_t f;
static int top;
static pvr_ptr_t target=(pvr_ptr_t)0xa4100000u;
int *__errno(void) { static int e; return &e; }
void *memalign(size_t a,size_t bytes) {
    CHECK(a==32 && bytes==sizeof(backing));
    return &backing;
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,
                      pvr_ptr_t p,pvr_filter_mode_t mode) {
    CHECK(p==target && w==1024 && h==512 && mode==PVR_FILTER_NONE);
    ++images;
    CHECK(fmt==(PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED|PVR_TXRFMT_X32_STRIDE));
    pvr_poly_cxt_col(c,list);
}
void pvr_poly_compile(pvr_poly_hdr_t *out,const pvr_poly_cxt_t *c) {
    (void)c;
    *out=(pvr_poly_hdr_t){0};
}
void pvr_sprite_cxt_txr(pvr_sprite_cxt_t *c,pvr_list_t l,int fmt,int w,int h,
                        pvr_ptr_t p,pvr_filter_mode_t mode) {
    (void)fmt;
    CHECK(p && w==128 && h==64 && l==PVR_LIST_TR_POLY && mode==PVR_FILTER_NONE);
    memset(c,0,sizeof(*c));
}
void pvr_sprite_compile(pvr_sprite_hdr_t *out,const pvr_sprite_cxt_t *c) {
    (void)c;
    *out=(pvr_sprite_hdr_t){0};
}

static unsigned rtts, displays, stride_writes, quads;
static bool offscreen, completed, late, wrong_pitch;
int pvr_wait_ready(void) { return 0; }
void dotr_pvr_prepare_ordered(void) {}
int dotr_pvr_enter_ordered_pass(void) { return 0; }
int pvr_list_begin(pvr_list_t list) { CHECK(list==PVR_LIST_TR_POLY); return 0; }
int pvr_list_finish(void) { return 0; }
int pvr_scene_set_background_plane(const pvr_background_plane_t *p) {
    CHECK(p && offscreen);
    return 0;
}
int pvr_scene_begin_rtt(pvr_ptr_t p,uint32_t w,uint32_t h,uint32_t pitch) {
    CHECK(p==target && w==640 && h==448 && pitch==640);
    offscreen=true;
    completed=false;
    ++rtts;
    return 0;
}
void pvr_txr_set_stride(size_t pitch) {
    CHECK(pitch==640 && completed && offscreen);
    ++stride_writes;
}
void pvr_scene_begin(void) { offscreen=false; ++displays; }
int pvr_scene_finish_tracked(pvr_render_ticket_t *t) {
    *t=(pvr_render_ticket_t){.id=rtts+displays,.to_texture=offscreen,
        .target=offscreen?target:NULL,.width=640,.height=448,.stride=wrong_pitch?1024:640};
    return 0;
}
int pvr_render_ticket_wait(const pvr_render_ticket_t *t,pvr_render_stage_t s,unsigned ms) {
    CHECK(t->id==rtts+displays && ms && s==(offscreen?PVR_RENDER_STAGE_COMPLETE:PVR_RENDER_STAGE_DISPLAYED));
    if(late) { errno=ETIMEDOUT; return -1; }
    completed=true;
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t,pvr_render_stage_t *s) {
    CHECK(t->id==rtts+displays);
    *s=completed?PVR_RENDER_STAGE_COMPLETE:PVR_RENDER_STAGE_RENDERING;
    return 0;
}

int pvr_prim(const void *data,size_t bytes) {
    if(data==&room->draw.image) {
        CHECK(!offscreen && stride_writes && completed);
        return 0;
    }
    if(stride_writes && !offscreen && data!=room->draw.batch && data!=&room->draw.atlas) {
        const pvr_vertex_t *q=data;
        CHECK(bytes==4*sizeof(*q));
        for(unsigned i=0;i<4;++i) {
            CHECK(q[i].u*1024==q[i].x && q[i].v*512==q[i].y-16-(quads!=0));
            CHECK(q[i].u<=640.f/1024 && q[i].v<=448.f/512);
        }
        ++quads;
        return 0;
    }
    if(data==&room->draw.atlas) return 0;
    CHECK(data==room->draw.batch && bytes && !(bytes%64));
    const pvr_sprite_txr_t *v=data;
    for(unsigned i=0; i<bytes/64; ++i,++cells) {
        unsigned row=cells/35;
        int x=5+(cells%35)*18, y=top+4+row*24+(row>=8?48:0);
        const loading_crop_t *p=&pages[cells<f.layer.prefix_cells ? f.layer.page : f.layer.previous_page];
        const pvr_sprite_txr_t ref={
            .flags=PVR_CMD_VERTEX_EOL,
            .ax=x,.ay=y+p->h,.az=1,.bx=x,.by=y,.bz=1,
            .cx=x+p->w,.cy=y,.cz=1,.dx=x+p->w,.dy=y+p->h,
            .auv=PVR_PACK_16BIT_UV(p->x/128.f,(p->y+p->h)/64.f),
            .buv=PVR_PACK_16BIT_UV(p->x/128.f,p->y/64.f),
            .cuv=PVR_PACK_16BIT_UV((p->x+p->w)/128.f,p->y/64.f)
        };
        CHECK(!memcmp(v+i,&ref,sizeof(ref)));
    }
    return 0;
}

__attribute__((noinline)) void loading_done(void) { __asm__ volatile(""); }
int main(void) {
    for(unsigned i=0;i<=128;++i) for(unsigned j=0;j<=128;++j) {
        f.fades[0].opacity=i;
        f.fades[1].opacity=j;
        CHECK(dotr_scene_hidden(f.fades,2)==(i==128 || j==128));
    }
    f.fades[1].opacity=0;
    CHECK(!prepare(false,NULL) && !images);
    f.fade_count=2;
    f.fades[0].opacity=128;
    CHECK(!dotr_loading_has_feedback(&f));
    f.fades[0].red=64;
    CHECK(dotr_loading_has_feedback(&f));
    f.fades[1].opacity=128;
    CHECK(!dotr_loading_has_feedback(&f));
    f.layer.draw_atlas=true;
    f.layer.label_rgba[3]=1;
    CHECK(dotr_loading_has_feedback(&f));
    f.fade_count=0;
    CHECK(!dotr_loading_has_feedback(&f));
    f.layer.label_rgba[3]=128;
    CHECK(dotr_loading_has_feedback(&f));
    f.layer.label_rgba[3]=0;
    atlas.ready=true;
    atlas.epoch=atlas.observed=7;
    atlas.surface.vram=(pvr_ptr_t)0xa4000000u;
    CHECK(!prepare(true,NULL) && !images);
    CHECK(!prepare(true,target) && images==1 && room->scanout==target);
    CHECK(!prepare(true,target) && images==1);
    CHECK(prepare(true,NULL)==-EBUSY);
    const unsigned prefixes[]={0,1,16,35,279,280,281,559};
    for(unsigned i=0;i<sizeof(prefixes)/sizeof(*prefixes);++i) {
        for(unsigned prev=0;prev<2;++prev) {
            cells=0;
            top=prev ? 0 : 16;
            f.layer.page=i%5;
            f.layer.previous_page=(i+4)%5;
            f.layer.prefix_cells=prefixes[i];
            f.layer.draw_previous=prev;
            f.layer.tile_alpha=prev ? 128 : 96;
            CHECK(dotr_loading_has_feedback(&f)==(bool)prev);
            CHECK(!dotr_loading_draw_base(&room->draw,&f,top));
            CHECK(cells==(prev ? 560 : prefixes[i]) && !room->draw.used);
        }
    }
    CHECK(DOTR_LOADING_BYTES==655360);
    pvr_render_ticket_t ticket={0};
    cells=0;
    late=true;
    CHECK(dotr_loading_room_present(&f,target,&ticket)==-ETIMEDOUT);
    CHECK(rtts==1 && !ticket.id && !displays && !stride_writes && cells==560);
    CHECK(dotr_loading_room_retire()==-EAGAIN);
    dotr_loading_frame_t other=f;
    CHECK(dotr_loading_room_present(&other,target,&ticket)==-EBUSY);
    late=false;
    CHECK(!dotr_loading_room_present(&f,target,&ticket));
    CHECK(rtts==1 && displays==1 && stride_writes==1 && quads>1 && ticket.id==2);
    f.layer.draw_atlas=false;
    CHECK(!dotr_loading_room_present(&f,target,&ticket));
    CHECK(displays==2 && rtts==1 && stride_writes==1);
    f.layer.draw_atlas=true;
    cells=0;
    wrong_pitch=true;
    CHECK(dotr_loading_room_present(&f,target,&ticket)==-EIO);
    CHECK(dotr_loading_room_retire()==-EBUSY && displays==2 && stride_writes==1);
    loading_done();
    return errors!=0;
}
