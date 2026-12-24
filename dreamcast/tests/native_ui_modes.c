/* Exercise the real mode initializers with controlled display and asset owners. */
#include "common.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/campaign_opening_mode.h"
#include "dreamcast/title.h"
#include <errno.h>

extern u8 g[] __asm__("_gameState");
static unsigned checks, failures, first_line, jobs, titles, openings, decks, campaigns;
static int native, selected;
static int entry, claims, legacy_stones;
extern u8 record[] __asm__("_campaignState");
static int active, busy, pending, retries, polls, resumed, modules, music;
_Alignas(32) u8 dotr_campaign_work[0x10000];
static const int *expected;
#define CHECK(e) do { ++checks; if(!(e)){ if(!failures) first_line=__LINE__; ++failures; } } while(0)
int unexpected(void) { CHECK(0); return 0; }
int ignore(void) { return 0; }
__attribute__((noinline)) int viewer_transition_result(void) { return failures!=0; }

int dotr_native_display_active(void) { return native; }
int dotr_native_title_release_legacy(void) { ++titles; return 0; }
int dotr_campaign_opening_mode_selected(void) { return selected; }
#ifdef DOTR_DREAMCAST_CAMPAIGN_MAP
/* No map owner during the initial opening or the Practice return. */
int dotr_map_route_active(void) { CHECK(!active && selected); return 0; }
int dotr_campaign_map_poll(void) { CHECK(!busy && !polls); return 0; }
#endif
void dotr_text_prepare_native_opening(void) { ++openings; }
s32 TkMc_Check_Main(s32 start) { CHECK(start==1); ++jobs; return 0; }
void SzDuel_InitBuildDeck(s32 side) { CHECK(!side); ++decks; }
void Taku_Camp_Data_Init(void) { ++campaigns; }
void Taku_Screen_Init(void) {}
void func_00195108(void *p,s32 bytes) { __builtin_memset(p,0,bytes); }
void dotr_campaign_opening_request_narration(void) { CHECK(selected); }
int dotr_campaign_opening_mode_begin(void) { claims+=selected; return selected; }
s32 SzModel_LoadMerge(s32 group, s32 set, s32 force) {
    if(group==3 && set==4 && !force)
        ++legacy_stones;
    else
        CHECK(group==5 && set==3 && force==1);
    return 1;
}
int dotr_campaign_opening_mode_poll(void) { CHECK(!pending); ++polls; return 0; }
uint64_t dotr_game_elapsed_us(void) { return 0; }
int dotr_text_retire_opening_pictures(void) {
    ++retries;
    return pending ? -EAGAIN : 0;
}
s32 SzFile_InqRequestEx(void) { return busy; }
int dotr_practice_mode_active(void) { return active; }
int dotr_first_practice_leave(void) { CHECK(active); active=0; return 0; }
int dotr_campaign_opening_world_resume(void) { CHECK(!active); ++resumed; return 0; }
s32 SzModel_IsModelLoading(s32 slot) { CHECK(slot==30); return 1; }
s32 SzEffect_LoadModule(s32 kind,s32 card,s32 mode,void *arg) {
    CHECK(!kind && card==400+modules%5 && !mode && !arg);
    ++modules;
    return 1;
}
s32 SzSound_PlayBGM(s32 id,s32 mode) {
    CHECK((id==24 && mode==(entry!=0)) || (id==25 && mode==1));
    music=id;
    return 1;
}

s32 SzText_LoadMerge(s32 set, s32 force) {
    CHECK(*expected && set==*expected);
    if(*expected) ++expected;
    CHECK(force==(set==4 || set==5));
    return 1;
}

static void enter(int mode, int previous, const int *sets) {
    __builtin_memset(g,0,0x230);
    g[0x21e]=previous;
    g[0x21f]=g[0x1f1]=mode;
    if(mode==10) SzGame_SetMenuNum(10,1); /* skip the blocking movie */
    if(mode==11) SzGame_SetMenuNum(11,entry);
    expected=sets;
    SzGame_ModeInit(mode);
    CHECK(!*expected);
}

int main(void) {
    const int none[]={0}, campaign[]={11,16,13,14,5,10,0};
    const int boot[]={11,0}, title[]={11,15,0};
    native=selected=1;
    enter(36,-1,none);
    enter(10,36,none);
    pending=1;
    enter(11,10,none);
#ifdef DOTR_NATIVE_TEXTURES
    CHECK(music==24 && modules==5 && !retries);
    g[0x22c]=3<<4;
    busy=1;
    SzGame_ModeAct();
    CHECK(!polls && !retries);
    busy=pending=0;
    SzGame_ModeAct();
    CHECK(polls==1 && !retries && (g[0x22c]>>4)==2);
#else
    CHECK(music==24 && modules==5 && retries==1);
    g[0x22c]=3<<4;
    busy=1;
    SzGame_ModeAct();
    CHECK(!polls && retries==1);
    busy=0;
    SzGame_ModeAct();
    CHECK(!polls && retries==2 && (g[0x22c]>>4)==3);
    pending=0;
    SzGame_ModeAct();
    CHECK(polls==1 && retries==3 && (g[0x22c]>>4)==2);
#endif
    enter(6,11,none);
    CHECK(jobs==1 && titles==1 && openings==1 && decks==1 && campaigns==1);
    /* A real Practice Pop resumes mode 11 with menu 1, not a new game. */
    __builtin_memset(g,0,0x230);
    g[0x222]=1;
    g[0x1f1]=11;
    g[0x1f2]=g[0x21f]=1;
    active=practiceDuelEnd=1;
    SzGame_SetMenuNum(11,1);
    SzGame_SetMode(11,-1);
    CHECK(!active && resumed==1 && !practiceDuelEnd && music==25 && modules==10);
#ifdef DOTR_NATIVE_TEXTURES
    CHECK(openings==2 && !retries && campaigns==2);
    enter(11,6,none);
    CHECK(openings==3 && !retries && campaigns==3);
#else
    CHECK(openings==2 && retries==4 && campaigns==2);
    enter(11,6,campaign);
    selected=0;
    enter(11,10,campaign);
    native=0;
    enter(36,-1,boot);
    enter(10,36,title);
    CHECK(jobs==2 && titles==1 && openings==2 && campaigns==4);
    const int direct[]={3,60,10,40,50}, tick[]={10040,10050,10070,11000,12000};
    const int fallback[]={11,16,13,14,5,0};
    native=1;
    for(unsigned i=0;i<5;++i) {
        entry=direct[i];
        for(selected=1;selected>=0;--selected) {
            const int old_claims=claims, old_merges=legacy_stones;
            const unsigned old_openings=openings;
            music=0;
            enter(11,6,selected?none:fallback);
            CHECK(claims==old_claims+selected && legacy_stones==old_merges+!selected);
            CHECK(openings==old_openings+selected);
            CHECK(*(s16 *)(record+0xc2)==tick[i] && record[0]==(entry==50));
            CHECK(music==(entry==60 || entry==10?25:24));
        }
    }
#endif
    return viewer_transition_result();
}
