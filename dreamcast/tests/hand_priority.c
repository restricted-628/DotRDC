/* Link the real hand control walk, with a controlled projection endpoint. */
#include "dreamcast/duel_card_draw.h"
#include <string.h>
#include <errno.h>
volatile unsigned checks, failures;
#define CHECK(c) do { ++checks; if(!(c)) ++failures; } while(0)
_Alignas(16) unsigned char duelState[0xd70], sideColors[16];
uint16_t D_00318118;
static _Alignas(16) unsigned char control[6][0xa0], card[6][0x94];
static int mode=1, fail=-1, facing=1;
static unsigned screens, worlds;
int64_t SzGame_GetMode(int which) { CHECK(which==1); return mode; }
void *SzDuel_GetCardControl(int id) { return (unsigned)id<6 ? control[id] : NULL; }
int dotr_duel_card_screen(void *p,int large,float x,float y) {
    CHECK(p && large && !x && !y); ++screens; return 0;
}
int dotr_duel_card_world(void *p,int large) {
    CHECK(p && large); ++worlds; return facing;
}
int dotr_duel_capture_card_draw(const void *source,const void *node,dotr_duel_card_draw_t *out) {
    int id=source ? (int)(uintptr_t)source-1 : 2;
    CHECK((unsigned)id<6 && node==card[id]);
    CHECK(source || !facing);
    if(id==fail) return -EIO;
    *out=(dotr_duel_card_draw_t){.material.picture=id,.count=4,
        .material.large=(card[id][0x81]>>4)&1};
    return 1;
}
__attribute__((noinline)) void hand_result(void) { __asm__ volatile(""); }
int main(void) {
    dotr_duel_hand_draw_t out;
    for(unsigned i=0;i<6;++i) {
        void *p=card[i];
        unsigned token=i+1;
        memcpy(control[i],&p,sizeof(p));
        memcpy(card[i]+0x90,&token,sizeof(token));
        duelState[0xd2c+i]=i;
        control[i][0x9f]=i==2 ? 0x40 : 4;
    }
    CHECK(!dotr_duel_capture_hand_draw(&out) && !out.count);
    duelState[0xd45]=1;
    CHECK(!dotr_duel_capture_hand_draw(&out) && out.count==6);
    CHECK(screens==5 && worlds==1);
    for(unsigned i=0;i<6;++i) {
        CHECK(out.cards[i].material.picture==5-i);
        CHECK(out.cards[i].mode==(i==3 ? DOTR_CARD_BOARD_DRAW : DOTR_CARD_HAND_FOREGROUND));
    }
    /* Summon and cancellation switch the next frame's size on the
     * back-facing tick. The current material must match its old UVs. */
    duelState[0xd47]=2;
    facing=0;
    CHECK(!dotr_duel_capture_hand_draw(&out) && !out.cards[3].material.large);
    CHECK((card[2][0x81]&0x50)==0x50);
    facing=1;
    CHECK(!dotr_duel_capture_hand_draw(&out) && out.cards[3].material.large);
    duelState[0xd67]=0x10;
    facing=0;
    CHECK(!dotr_duel_capture_hand_draw(&out) && out.cards[3].material.large);
    CHECK(!(card[2][0x81]&0x50));
    facing=1;
    CHECK(!dotr_duel_capture_hand_draw(&out) && !out.cards[3].material.large);
    card[4][0x83]=0x40;
    CHECK(!dotr_duel_capture_hand_draw(&out) && out.count==5);
    fail=2;
    CHECK(dotr_duel_capture_hand_draw(&out)==-EIO && !out.count);
    mode=11;
    CHECK(!dotr_duel_capture_hand_draw(&out) && !out.count);
    hand_result();
    return failures!=0;
}
