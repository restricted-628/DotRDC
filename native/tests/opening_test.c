#include "opening.h"
#include <stdio.h>
#define CHECK(x) do { if(!(x)) { printf("DOTR OPENING TEST FAIL line=%d: %s\n", __LINE__, #x); return 1; } } while(0)
int opening_selftest(void) {
    static const int pages[] = {1,2,3,4,5,6,7,8,9,11,12,13,14,15};
    opening_init();
    CHECK(opening_state()->cinemaState==0&&opening_bar_height(opening_state())==244);
#ifndef __DREAMCAST__
    extern unsigned test_music_requests(void);unsigned music=test_music_requests();
#endif
    for(unsigned i=1;i<=15;++i) {
        opening_act(0,0);
        unsigned cover=128+(i<15?116-8*i:0);
        CHECK(opening_bar_height(opening_state())==cover&&opening_state()->talkPage==0);
        CHECK(opening_state()->cinemaCut[0]==64&&opening_state()->cinemaCut[1]==64);
#ifndef __DREAMCAST__
        CHECK(test_music_requests()==music+1);
#endif
    }
    CHECK(opening_state()->cinemaState == 2);
    opening_act(0,0);
    CHECK(opening_state()->talkPage == 1 && opening_state()->talkStep == 2);
    /* Pressing during reveal cannot skip. */
    opening_act(DOTR_CONFIRM,DOTR_CONFIRM);
    CHECK(opening_state()->talkPage == 1 && opening_state()->talkStep == 2);
    for(unsigned p=0;p<sizeof(pages)/sizeof(*pages);++p) {
        for(int f=0; f<250 && opening_state()->talkStep != 4; ++f) opening_act(0,0);
        const opening_state_t *s = opening_state();
        CHECK(s->talkStep == 4 && s->talkPage == pages[p]);
        CHECK(s->talkMessage == pages[p]+0x7ec);
        for(int j=0;j<4;++j) CHECK(s->unk5380[0][j] == 128);
        if(s->talkMessage == 0x7f0) CHECK(s->unk542C[0] == 100);
        if(s->talkMessage == 0x7f1) CHECK(s->unk542C[1] == 100);
        if(s->talkMessage == 0x7f3) CHECK(s->unk542C[2] == 100);
        if(s->talkMessage == 0x7f4) CHECK(s->unk542C[3] == 100);
        if(s->talkMessage == 0x7fa) CHECK(s->unk542C[4] == 100);
        for(int f=0;f<5;++f) opening_act(0,0);
        CHECK(s->talkPage == pages[p] && s->talkStep == 4);
        opening_act(DOTR_CONFIRM,DOTR_CONFIRM);
        CHECK(s->talkStep != 4);
    }
    for(int f=0;f<250 && !opening_state()->complete;++f) opening_act(0,0);
    CHECK(opening_state()->complete && opening_state()->talkStep == 12);
    for(int j=0;j<5;++j) CHECK(opening_state()->unk542C[j] == 200);
    opening_act(DOTR_CONFIRM,DOTR_CONFIRM);
    CHECK(opening_state()->talkPage == 15 && opening_state()->complete);
    opening_init();
    CHECK(!opening_state()->complete && opening_state()->talkPage == 0);
    for(int j=0;j<5;++j) CHECK(opening_state()->unk542C[j] == 0);
    puts("DOTR OPENING TEST PASS: closed244_to_letterbox128=1 music_at_event_once=1, 14 original pages, fade/input gates, five picture motions, 3D frontier and restart");
    return 0;
}
