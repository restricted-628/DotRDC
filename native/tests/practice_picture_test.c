/* Application selection/pinning against the actual fork's residency code.
 * Render retirement and transfers are mocked; this is not GPU/DMA proof. */
#include <dc/pvr.h>
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "duel_ui.h"
#include "tutorial_assets.h"
#define TEST_BASE (PVR_RAM_INT_BASE+0x10000u)
#define PVR_RENDER_ID_INVALID 0
#define PVR_RENDER_STAGE_COMPLETE 3
#define PVR_FILTER_NONE 0
static unsigned allocations,frees,waits,uploads;
static bool retired=true,wait_fails,load_fails;
static struct {unsigned id;} last_render;
static tutorial_state_t state;
static duel_ui_state_t ui;
static unsigned hand[5],contents[12];
static void arch_panic(const char *s) {fprintf(stderr,"%s\n",s);abort();}
pvr_ptr_t pvr_mem_malloc(size_t bytes) {assert(bytes==5*18432);++allocations;return (void *)(uintptr_t)TEST_BASE;}
void pvr_mem_free(pvr_ptr_t ptr) {assert(retired&&(uintptr_t)ptr==TEST_BASE);++frees;}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {assert(retired&&!s->owns_vram);memset(s,0,sizeof(*s));}
size_t pvr_mem_available(void) {return 0;}
static unsigned pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {assert(s->width==256&&s->height==256);return 0;}
static int pvr_render_ticket_wait(const void *ticket,int stage,unsigned ms) {
    assert(ticket==&last_render&&stage==PVR_RENDER_STAGE_COMPLETE&&ms==5000);++waits;
    if(wait_fails) {errno=ETIMEDOUT;return -1;}retired=true;return 0;
}
static void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,int list,unsigned format,unsigned w,unsigned h,void *vram,int filter) {
    (void)list;(void)format;(void)filter;assert(w==256&&h==256);memset(c,0,sizeof(*c));c->txr.base=vram;
}
static void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    assert(c->txr.alpha&&c->blend.src==PVR_BLEND_ONE&&c->blend.dst==PVR_BLEND_ZERO);
    memset(h,0,sizeof(*h));memcpy(h,&c->txr.base,sizeof(c->txr.base));
}
const tutorial_state_t *tutorial_state(void) {return &state;}
duel_ui_state_t duel_ui_state(void) {return ui;}
s32 SzDuel_InqHand(s32 player,s32 slot) {assert(player==0&&slot>=0&&slot<5);return hand[slot];}
typedef struct {const char *path;size_t bytes;unsigned crc;void *destination;} texture_read_t;
static bool load_direct_batch(texture_read_t *jobs,size_t count) {
    assert(retired);
    for(size_t j=0;j<count;++j) {
        unsigned i=0;while(i<TUTORIAL_PICTURE_COUNT&&strcmp(jobs[j].path,tutorial_pictures[i].path))++i;
        assert(i<TUTORIAL_PICTURE_COUNT&&jobs[j].bytes==18432&&jobs[j].crc==tutorial_pictures[i].crc);
        size_t slot=((uintptr_t)jobs[j].destination-TEST_BASE)/18432;assert(slot<5);contents[slot]=i;++uploads;
        if(load_fails) {errno=EIO;return false;}
    }
    return true;
}
#include "../src/renderer/practice_picture.inc"
static void validate(void) {
    pvr_txr_residency_status_t s;assert(pvr_txr_residency_get_status(&practice_pictures,&s)==0);
    unsigned pins=0;
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i)if(practice_picture_live[i]) {
        ++pins;assert(contents[practice_picture_handles[i].slot]==i);
        void *vram;memcpy(&vram,practice_picture_header(i),sizeof(vram));
        assert(vram==practice_picture_surfaces[practice_picture_handles[i].slot].vram);
    }
    assert(s.pin_count==pins&&s.pinned_slots==pins&&s.loading_slots==0);
}
static void submit(void) {validate();last_render.id=1;retired=false;}
int main(void) {
    assert(practice_pictures_init());ui.card=CARD_NONE;
    /* Repeated frames and duplicate cards must not add pins or upload again. */
    ui.in_hand=true;ui.players[0].hand=5;
    for(unsigned i=0;i<5;++i)hand[i]=tutorial_pictures[i/2].card;
    ui.in_hand=false;
    assert(practice_pictures_prepare(hand));validate();assert(uploads==3);submit();
    ui.in_hand=true;
    ui.card=hand[0];assert(practice_pictures_prepare(NULL));validate();assert(uploads==3);submit();
    unsigned old_waits=waits;assert(practice_pictures_prepare(NULL));assert(waits==old_waits&&uploads==3);validate();
    /* Failed retirement leaves the old set, headers and pins untouched. */
    hand[4]=tutorial_pictures[5].card;wait_fails=true;
    assert(!practice_pictures_prepare(NULL));assert(uploads==3);validate();wait_fails=false;
    assert(practice_pictures_prepare(NULL));validate();submit();
    /* Cycle the catalog far past capacity and preserve needed ready entries. */
    for(unsigned i=0;i<TUTORIAL_PICTURE_COUNT;++i) {
        hand[0]=tutorial_pictures[0].card;hand[1]=tutorial_pictures[TUTORIAL_PICTURE_COUNT-1].card;
        hand[2]=hand[3]=hand[4]=tutorial_pictures[i].card;
        assert(practice_pictures_prepare(NULL));submit();
    }
    ui.in_hand=false;ui.card=CARD_NONE;ui.hidden=true;
    assert(practice_pictures_prepare(NULL));validate();submit();
    /* Hidden enemy art is not acquired; combat, info and destruction are. */
    ui.card=tutorial_pictures[8].card;assert(practice_pictures_prepare(NULL));validate();
    state.control=TUTORIAL_BATTLE;state.battle_cards[0]=tutorial_pictures[10].card;state.battle_cards[1]=tutorial_pictures[11].card;
    assert(practice_pictures_prepare(NULL));submit();
    state.control=TUTORIAL_INFO;state.info_card=tutorial_pictures[12].card;
    assert(practice_pictures_prepare(NULL));submit();
    state.control=TUTORIAL_HAND_DESTROY;state.hand_destroy_card=tutorial_pictures[13].card;
    assert(practice_pictures_prepare(NULL));submit();
    /* Fail a fresh transfer, require no published/loading pins, then retry. */
    unsigned missing=0;for(;missing<TUTORIAL_PICTURE_COUNT;++missing) {
        bool ready=false;for(unsigned j=0;j<5;++j)ready|=practice_picture_slots[j].state==PVR_TXR_RESIDENCY_READY&&practice_picture_slots[j].identifier==missing;
        if(!ready)break;
    }
    assert(missing<TUTORIAL_PICTURE_COUNT);state.hand_destroy_card=tutorial_pictures[missing].card;
    load_fails=true;assert(!practice_pictures_prepare(NULL));validate();load_fails=false;
    assert(practice_pictures_prepare(NULL));submit();
    assert(pvr_render_ticket_wait(&last_render,PVR_RENDER_STAGE_COMPLETE,5000)==0);
    practice_pictures_release();assert(allocations==1&&frees==1);
    puts("DOTR PICTURE CACHE HOST PASS selection=1 repeated_frames=1 duplicates=1 fence_failure=1 lru=1 failed_upload_retry=1 release=1");
}
