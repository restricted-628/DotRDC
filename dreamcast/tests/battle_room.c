/* Real display bank retirement and battle subscene; controlled media and PVR. */
#define dotr_native_unsupported display_unsupported
#include "../platform/kos_display.c"
#undef dotr_native_unsupported
#include "battle_room.h"
#include "practice_actor_game.h"

volatile unsigned checks, first;
extern volatile unsigned cases, failures;
extern int run_duel(void);
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first=__LINE__; } while(0)

static dotr_battle_room_t room;
static dotr_battle_frame_t frames[3];
static int board[2], reads, closing, published, ticket_error;
static unsigned stage, begins, drops, invalidations, loans, held[2];
static pvr_render_stage_t progress;
static int verify(const void *d, size_t n, const uint8_t hash[32]) {
    (void)d; (void)n; (void)hash;
    return 0;
}
int pvr_render_ticket_get_stage(const pvr_render_ticket_t *t, pvr_render_stage_t *s) {
    CHECK(t->id==81);
    if(ticket_error) { errno=EIO; return -1; }
    *s=progress;
    return 0;
}
static void invalidate(void) { ++invalidations; }
static void release(const void *frame) {
    CHECK(progress>=PVR_RENDER_STAGE_COMPLETE);
    if(frame==&board[0] || frame==&board[1]) ++drops;
    else CHECK(!dotr_battle_frame_release((dotr_battle_frame_t *)frame));
}
static const dotr_native_world_renderer_t renderer={.release=release,.invalidate_palette=invalidate};
int dotr_battle_field_palettes(unsigned s) { return s==stage ? 2 : -EINVAL; }
int dotr_battle_fields_begin(dotr_battle_fields_t *o, unsigned s, unsigned bank, unsigned count,
                             uint32_t medium, dotr_model_verify_t v) {
    CHECK(!o->state && s==stage && bank==1 && count==3 && medium==9 && v==verify);
    o->state=(void *)&room;
    ++begins;
    return 0;
}
int dotr_battle_fields_poll(dotr_battle_fields_t *o, uint32_t medium) {
    CHECK(o->state && medium==9);
    return reads;
}
int dotr_battle_fields_publish(dotr_battle_fields_t *o, uint32_t medium) {
    CHECK(o->state && medium==9 && !published && !reads && !world_banks[0].frame && !world_banks[1].frame);
    published=1;
    return 0;
}
int dotr_battle_fields_close(dotr_battle_fields_t *o) {
    if(loans || closing) return -EAGAIN;
    CHECK(!held[0] && !held[1]);
    o->state=NULL;
    published=0;
    return 0;
}
int dotr_battle_fields_acquire(dotr_battle_fields_t *o, uint32_t medium, dotr_battle_field_view_t *v) {
    CHECK(published && medium==9 && loans<3);
    ++loans;
    v->lease=++o->serial;
    v->stage=stage;
    return 0;
}
int dotr_battle_fields_release(dotr_battle_fields_t *o, uint32_t lease) {
    CHECK(published && loans && lease && lease<=o->serial);
    --loans;
    return 0;
}

static dotr_practice_actor_slot_t actors[2], replacement;
static dotr_practice_actor_view_t views[2];
static dotr_practice_model_asset_t assets[2]={{.slot=31},{.slot=22}};
static dotr_practice_model_draw_t models[2]={{.asset=&assets[0]},{.asset=&assets[1]}};
static int swapped, delay_actor, release_error;
int dotr_battle_actor_slots(int slots[2]) { slots[0]=31; slots[1]=22; return 0; }
dotr_practice_actor_slot_t *dotr_practice_actor_game_draw_slot(int slot) {
    return swapped ? &replacement : actors+(slot==22);
}
int dotr_practice_actor_game_status(int slot) { (void)slot; return -ENOENT; }
int dotr_practice_actor_slot_acquire(dotr_practice_actor_slot_t *o, uint32_t medium,
    const dotr_practice_actor_view_t **v, uint32_t *lease) {
    CHECK(medium==9 && !swapped);
    unsigned i=o-actors;
    if(i && delay_actor) return -EAGAIN;
    ++held[i];
    *v=&views[i];
    *lease=++o->sequence;
    return 0;
}
const dotr_practice_actor_mesh_t *dotr_practice_actor_slot_mesh(
    const dotr_practice_actor_slot_t *o, uint32_t lease) {
    CHECK(lease==o->sequence);
    return (const void *)&models[o-actors];
}
const dotr_practice_model_draw_t *dotr_practice_actor_mesh_draw(const dotr_practice_actor_mesh_t *m) {
    return (const void *)m;
}
int dotr_practice_actor_slot_release(dotr_practice_actor_slot_t *o, uint32_t lease) {
    CHECK(o!=&replacement && lease && lease<=o->sequence);
    if(o==actors && release_error) return -EIO;
    CHECK(held[o-actors]);
    --held[o-actors];
    return 0;
}
static int enter(void) { return dotr_battle_room_enter(&room,&renderer,stage,1,3,9,verify); }

/* Called from the real D38 case 2/7 retry loop. The media and PVR endpoints
 * still control readiness; publication and replay retirement are not forced. */
int room_enter_tick(unsigned selected, int wait) {
    stage=selected;
    reads=wait;
    int rc=enter();
    if(!rc) {
        CHECK(published && room.active);
        for(int i=0; i<2; ++i) {
            CHECK(!dotr_battle_frame_acquire(&room,9,&frames[i]));
            world_banks[i].frame=&frames[i];
            bank_kind[i]=FRAME_WORLD;
        }
    }
    return rc;
}
int room_leave_tick(int wait) {
    progress=wait ? PVR_RENDER_STAGE_RENDERING : PVR_RENDER_STAGE_COMPLETE;
    int rc=dotr_battle_room_leave(&room);
    CHECK(rc==wait && loans==(wait ? 2u : 0u) && published==!!wait);
    return rc;
}

__attribute__((noinline)) void room_result(void) { __asm__ volatile("nop"); }
int main(void) {
    native_active=1;
    world_renderer=&renderer;
    last.id=81;
    views[0].slot=31;
    views[1].slot=22;
    pvr_txr_surface_t surface={.format=PVR_TXR_SURFACE_PAL8BPP};
    pvr_chunk_texture_binding_t binding={.surface=&surface};
    views[1].animated_textures.table=(pvr_chunk_texture_table_t){&binding,1};
    reads=-EAGAIN;
    CHECK(enter()==-EAGAIN);
    closing=1;
    CHECK(dotr_battle_room_leave(&room)==-EAGAIN && !invalidations);
    CHECK(enter()==-EBUSY);
    closing=0;
    CHECK(!dotr_battle_room_leave(&room) && !room.fields.state);
    for(stage=0; stage<10; ++stage) {
        for(int i=0; i<2; ++i) {
            bank_kind[i]=FRAME_WORLD;
            world_banks[i].frame=&board[i];
        }
        waiting_bank=1;
        world_history_id=81;
        world_palette_live=true;
        progress=PVR_RENDER_STAGE_RENDERING;
        reads=-EAGAIN;
        CHECK(enter()==-EAGAIN && begins==stage+2);
        CHECK(dotr_battle_room_enter(&room,&renderer,stage,1,3,10,verify)==-ESTALE);
        reads=0;
        CHECK(enter()==-EAGAIN && !published);
        ticket_error=1;
        CHECK(enter()==-EIO && drops==2*stage && world_history_id && world_palette_live);
        ticket_error=0;
        progress=PVR_RENDER_STAGE_COMPLETE;
        recording=FRAME_WORLD;
        CHECK(enter()==-EBUSY && waiting_bank==1);
        recording=0;
        CHECK(!enter() && !enter() && published && drops==2*stage+2);
        CHECK(!world_history_id && !world_palette_live && waiting_bank==-1);
        CHECK(invalidations==2*stage+1 && world_renderer==&renderer);
        CHECK(dotr_battle_frame_acquire(&room,8,frames)==-ESTALE);
        delay_actor=1;
        CHECK(dotr_battle_frame_acquire(&room,9,frames)==-EAGAIN && !loans && !held[0]);
        delay_actor=0;
        views[1].slot=25;
        CHECK(dotr_battle_frame_acquire(&room,9,frames)==-ESTALE && !loans && !held[0] && !held[1]);
        views[1].slot=22;
        binding.palette=1;
        surface.format=PVR_TXR_SURFACE_PAL8BPP;
        CHECK(dotr_battle_frame_acquire(&room,9,frames)==-ENOSPC && !loans && !held[0] && !held[1]);
        binding.palette=47;
        surface.format=PVR_TXR_SURFACE_PAL4BPP;
        CHECK(dotr_battle_frame_acquire(&room,9,frames)==-ENOSPC && !loans && !held[0] && !held[1]);
        binding.palette=48;
        for(int i=0; i<3; ++i) {
            CHECK(!dotr_battle_frame_acquire(&room,9,&frames[i]));
            CHECK(frames[i].actors[0]==models && frames[i].actors[1]==models+1);
            CHECK(dotr_battle_frame_acquire(&room,9,&frames[i])==-EBUSY);
            if(i<2) {
                bank_kind[i]=FRAME_WORLD;
                world_banks[i].frame=&frames[i];
            }
        }
        swapped=1;
        progress=PVR_RENDER_STAGE_RENDERING;
        CHECK(dotr_battle_room_leave(&room)==-EAGAIN && loans==3 && held[0]==3);
        progress=PVR_RENDER_STAGE_DISPLAYED;
        CHECK(dotr_battle_room_leave(&room)==-EAGAIN && loans==1 && held[0]==1 && held[1]==1);
        CHECK(dotr_battle_frame_acquire(&room,9,frames)==-ESTALE);
        release_error=1;
        CHECK(dotr_battle_frame_release(&frames[2])==-EIO && !held[1] && held[0] && loans);
        release_error=0;
        CHECK(!dotr_battle_frame_release(&frames[2]) && !loans && !held[0]);
        CHECK(!dotr_battle_room_leave(&room) && !published && invalidations==2*stage+2);
        CHECK(room.fields.serial==7*(stage+1));
        swapped=0;
    }
    CHECK(!run_duel());
    CHECK(cases && begins==21 && !published && !loans && !held[0] && !held[1]);
    room_result();
    return !!failures;
}
