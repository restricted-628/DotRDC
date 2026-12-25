/* Real HUD, game panel callbacks, cinema and display descriptor. Simulate
 * the field/crop, extra layer media, heap and tracked display endpoints. */
#include "campaign_map_present.h"
#include "campaign_map_world.h"
#include "duel_dialog.h"
#include "picture_draw.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>

static unsigned failure, medium=7, ticks, turns, draws, releases, active, held, finish_wait;
static unsigned switches, closing, refuse, fault, used;
static const dotr_native_world_renderer_t *display;
static _Alignas(32) uint8_t pool[512*1024], scratch[128*1024];
static dotr_practice_model_work_t work;
static uint32_t digest[4];
extern int map_hud_drained(void);
#define REQUIRE(x) do { if(!(x) && !failure) failure=__LINE__; } while(0)

void *aligned_alloc(size_t a, size_t n) {
    if(refuse || a!=32 || n%32 || n>sizeof pool-used) return NULL;
    void *p=pool+used;
    used+=n;
    ++held;
    return p;
}
void free(void *p) {
    if(!p) return;
    REQUIRE(held && (uintptr_t)p>=(uintptr_t)pool && (uintptr_t)p<(uintptr_t)pool+used);
    --held;
}
static uint32_t generation(void) { return medium; }
static int verify(const void *p,size_t n,const uint8_t *sha) { return p && n && sha; }

int dotr_native_world_switch(const dotr_native_world_renderer_t *r) {
    if(!switches++) return -EAGAIN;
    display=r;
    return 0;
}
static unsigned ahead;
int dotr_native_world_submit_ahead(const void *frame) {
    REQUIRE(frame && ticks>=2 && ticks<=3);
    ++ahead;
    return ticks==3;
}
int dotr_native_world_preceding_ticket(pvr_render_ticket_t *t) {
    t->id=ahead==2 ? 19 : 18;
    return 0;
}
/* The delayed map panel must never request a deck gallery picture. */
int dotr_picture_append(const dotr_picture_frame_t *frame,dotr_picture_binding_t binding,
                        const dotr_native_picture_t *picture,void *p,size_t capacity,size_t *used) {
    (void)frame; (void)binding; (void)picture; (void)p; (void)capacity; (void)used;
    REQUIRE(0);
    return -ENOTSUP;
}
/* No help/quit dialog in this delayed replay fixture. */
int dotr_map_popup_capture(dotr_duel_modal_t *popup) {
    *popup=(dotr_duel_modal_t){0};
    return 0;
}
static _Alignas(32) uint32_t fx[8];
static unsigned fx_loads;
int dotr_map_fx_activate(void) { REQUIRE(active); ++fx_loads; return 0; }
bool dotr_native_world_palette_retained(void) { return draws>0 && draws!=3; }
void pvr_fog_vertex_color(float r,float g,float b) { REQUIRE(r==1 && !g && !b); }
int dotr_native_world_submit_letterboxed(const dotr_world_span_t *s,const dotr_fade_color_t *f,
                                         size_t count,pvr_render_ticket_t *t) {
    REQUIRE(count==1 && f->opacity==51 && active);
    const unsigned tick=*(const uint32_t *)s[0].packets;
    REQUIRE(tick>0 && tick<=3);
    if(!tick || tick>3) return -EINVAL;
    uint32_t hash=0;
    for(unsigned i=0;i<DOTR_WORLD_LIST_COUNT;i++) {
        const uint8_t *data=s[i].packets;
        if(tick>1 && tick==ticks) {
            REQUIRE((uintptr_t)data>=(uintptr_t)scratch &&
                    (uintptr_t)data+s[i].bytes<=(uintptr_t)scratch+sizeof scratch);
        } else REQUIRE((uintptr_t)data>=(uintptr_t)pool &&
                       (uintptr_t)data+s[i].bytes<=(uintptr_t)pool+used);
        if(i==DOTR_WORLD_ORDERED_FIELD) {
            REQUIRE(s[i].bytes==64);
            REQUIRE(*(const uint32_t *)(data+32)==tick+100);
        } else REQUIRE(i==DOTR_WORLD_ORDERED_UI ? s[i].bytes>8000 : s[i].bytes==32);
        for(size_t j=0;j<s[i].bytes;j++) hash=hash*31+data[j];
    }
    if(digest[tick]) REQUIRE(hash==digest[tick]);
    digest[tick]=hash;
    t->id=++draws;
    return 0;
}
int dotr_campaign_map_arm(unsigned bank,uint32_t m,dotr_model_verify_t fn) {
    REQUIRE(bank==3 && m==7 && fn==verify);
    return 0;
}
int dotr_campaign_map_capture(dotr_campaign_map_frame_t *b,uint32_t m,
        dotr_practice_model_work_t *w,const dotr_field_packet_buffer_t c[2],
        void *color,size_t n,const dotr_campaign_map_ui_t *ui) {
    REQUIRE(m==7 && w==&work && c[1].packets!=color && n==32);
    b->lease=++ticks;
    b->scene.has_fog=true;
    b->scene.fog_rgba[0]=255;
    dotr_field_packet_buffer_t *spans[]={&b->scene.opaque,&b->scene.cutout,&b->scene.ordered,&b->sorted};
    for(unsigned i=0;i<4;i++) {
        spans[i]->bytes=32;
        *(uint32_t *)spans[i]->packets=ticks;
    }
    /* First frame needs the packed fallback. Later frames have room
     * for the suffix in ordered-field storage. */
    if(ticks>1) {
        b->scene.ordered.packets=scratch+224;
        b->scene.ordered.capacity=64;
        *(uint32_t *)b->scene.ordered.packets=ticks;
    }
    fx[0]=ticks+100;
    b->effects=(dotr_field_packet_buffer_t){fx,sizeof fx,sizeof fx};
    finish_wait=2;
    return dotr_campaign_map_after(ui);
}
int dotr_campaign_map_finish(dotr_campaign_map_frame_t *b,const pvr_render_ticket_t *prev) {
    REQUIRE(prev && prev->id==18 && !b->complete);
    if(finish_wait==2) { --finish_wait; return -EAGAIN; }
    b->complete=true;
    return 0;
}
int dotr_campaign_map_activate(const dotr_campaign_map_frame_t *b) {
    return b->complete && b->lease ? 0 : -ESTALE;
}
int dotr_campaign_map_retire(dotr_campaign_map_frame_t *b) {
    REQUIRE(b->lease!=0);
    b->lease=0;
    ++releases;
    return 0;
}
int dotr_campaign_map_close(void) {
    static unsigned attempts;
    REQUIRE(!active);
    if(!attempts++) return -EAGAIN;
    return 0;
}
static int event(const dotr_map_layer_sink_t *s,int id) { (void)s; (void)id; return -ENOTSUP; }
static int rival(const dotr_map_layer_sink_t *s,const dotr_map_opponent_t *o) {
    (void)s; (void)o; return -ENOTSUP;
}
static unsigned captures, loads;
int dotr_duel_capture_map_reward(int side,int x,int rotation,dotr_duel_card_draw_t *out) {
    REQUIRE(side==0 && x==-256 && rotation==22 && ++captures==ticks);
    *out=(dotr_duel_card_draw_t){.count=4,.material={
        .face=ticks==1?DOTR_CARD_BLANK:DOTR_CARD_BACK,.skin=6+ticks,.large=1}};
    for(unsigned i=0;i<4;i++) out->corners[i].reciprocal_w=1.f/(10+i);
    return 1;
}
int dotr_duel_field_base_step(dotr_vram_read_t *r,pvr_txr_surface_t *s,unsigned role) {
    REQUIRE(role==(ticks==1?7:8+ticks) && s->vram);
    if(!r->request) { r->request=r; return -EAGAIN; }
    r->request=NULL;
    ++loads;
    return 0;
}
static int talk(const dotr_map_layer_sink_t *s) {
    REQUIRE(s->panel->owner && s->ordered->bytes && !(active & (1u<<s->index)));
    active |= 1u<<s->index;
    ++turns;
    return fault ? -EAGAIN : 0;
}
static int finish(const dotr_map_layer_sink_t *s,const pvr_render_ticket_t *t) {
    REQUIRE(t->id==18 && (active & (1u<<s->index)) && loads==ticks);
    const pvr_vertex_t *v=(void *)((uint8_t *)s->ordered->packets+s->ordered->bytes-128);
    REQUIRE(v[0].z==0.1f && v[3].flags==PVR_CMD_VERTEX_EOL);
    if(finish_wait) { --finish_wait; return -EAGAIN; }
    return 0;
}
static int activate(unsigned i) { return active & (1u<<i) ? 0 : -ESTALE; }
static int retire(unsigned i) {
    REQUIRE(active & (1u<<i));
    active &= ~(1u<<i);
    return 0;
}
static int stop(void) { return closing++ ? 0 : -EAGAIN; }

int map_present_test(void) {
    dotr_map_presenter_t p={
        .medium=generation,.verify=verify,.work=&work,
        .layers={event,talk,rival,finish,activate,retire,stop}
    };
    const unsigned order[]={0,3,2,1};
    for(unsigned i=0;i<4;i++) p.scratch.lists[order[i]]=(dotr_practice_frame_buffer_t){scratch+32*i,32};
    for(unsigned i=0;i<2;i++) p.scratch.actor_coverage[i]=(dotr_practice_frame_buffer_t){scratch+128+32*i,32};
    p.scratch.lists[4]=(dotr_practice_frame_buffer_t){scratch+288,sizeof scratch-288};
    p.scratch.tint=p.scratch.lists[4];
    REQUIRE(dotr_map_present_enter(&p)==-EINVAL && !switches);
    p.scratch.tint=(dotr_practice_frame_buffer_t){scratch+192,32};
    REQUIRE(dotr_map_present_enter(&p)==-EAGAIN && !held);
    REQUIRE(!dotr_map_present_enter(&p) && display && held==1);
    REQUIRE(display->accepts(11) && !display->accepts(1) && display->tile_major);
    REQUIRE(display->prepare(1)==-ENOTSUP);
    /* Start the first font band, then verify one and queue the next on
     * each pass. The fourth completion admits the first map tick. */
    for(unsigned i=0;i<4;i++) REQUIRE(display->prepare(11)==-EAGAIN && !ticks);
    const void *frames[3]={0};
    for(unsigned i=0;i<3;i++) {
        REQUIRE(display->prepare(11)==-EAGAIN && ticks==i+1);
        REQUIRE(display->capture(11,&frames[i])==-EBUSY && !frames[i]);
        REQUIRE(display->prepare(11)==-EAGAIN && turns==ticks);
        REQUIRE(display->prepare(11)==-EAGAIN && captures==ticks);
        REQUIRE(!display->prepare(11) && !display->prepare(11) && turns==i+1);
        refuse=1;
        if(!i) {
            REQUIRE(display->capture(11,&frames[i])==-ENOMEM && !frames[i]);
            refuse=0;
        }
        REQUIRE(!display->capture(11,&frames[i]) && frames[i] && held==(i ? i+1 : 2));
        refuse=0;
        if(!i) memset(scratch,0xa5,sizeof scratch);
        for(unsigned j=0;j<=i;j++) {
            dotr_fade_color_t fade={.opacity=51};
            pvr_render_ticket_t t={0};
            REQUIRE(!display->submit(frames[j],&fade,1,&t) && t.id==draws && digest[j+1]);
        }
    }
    REQUIRE(fx_loads==2);
    REQUIRE(display->prepare(11)==-EBUSY && ticks==3 && draws==6);
    medium=9;
    REQUIRE(display->submit(frames[0],NULL,0,NULL)==-ESTALE && draws==6);
    medium=7;
    display->release(frames[0]);
    fault=1;
    REQUIRE(display->prepare(11)==-EBUSY && ticks==4 && ahead==2);
    REQUIRE(display->prepare(11)==-EBUSY && turns==4);
    REQUIRE(display->close()==-EAGAIN);
    display->release(frames[2]);
    display->release(frames[1]);
    REQUIRE(display->close()==-EAGAIN && !active && held==1 && !closing);
    /* The card bases belong to the room until the last layer closes. */
    REQUIRE(display->close()==-EAGAIN && closing==1 && held==1 && !map_hud_drained());
    REQUIRE(!display->close() && !held && releases==4 && map_hud_drained());
    return failure;
}
