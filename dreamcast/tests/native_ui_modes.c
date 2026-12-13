/* Exercise the real mode initializers with controlled display and asset owners. */
#include "common.h"
#include "dreamcast/native_scene.h"
#include "dreamcast/campaign_opening_mode.h"
#include "dreamcast/title.h"

extern u8 g[] __asm__("_gameState");
static unsigned checks, failures, first_line, jobs, titles, openings, decks, campaigns;
static int native, selected;
static const int *expected;
#define CHECK(e) do { ++checks; if(!(e)){ if(!failures) first_line=__LINE__; ++failures; } } while(0)
int unexpected(void) { CHECK(0); return 0; }
int ignore(void) { return 0; }
__attribute__((noinline)) int viewer_transition_result(void) { return failures!=0; }

int dotr_native_display_active(void) { return native; }
int dotr_native_title_release_legacy(void) { ++titles; return 0; }
int dotr_campaign_opening_mode_selected(void) { return selected; }
void dotr_text_prepare_native_opening(void) { ++openings; }
s32 TkMc_Check_Main(s32 start) { CHECK(start==1); ++jobs; return 0; }
void SzDuel_InitBuildDeck(s32 side) { CHECK(!side); ++decks; }
void TkCamp_Init(int mode) { CHECK(!mode); ++campaigns; }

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
    expected=sets;
    SzGame_ModeInit(mode);
    CHECK(!*expected);
}

int main(void) {
    const int none[]={0}, opening[]={16,13,5,0}, campaign[]={11,16,13,14,5,0};
    const int deck[]={4,0}, boot[]={11,0}, title[]={11,15,0};
    native=selected=1;
    enter(36,-1,none);
    enter(10,36,none);
    enter(11,10,opening);
    enter(6,11,deck);
    CHECK(jobs==1 && titles==1 && openings==1 && decks==1 && campaigns==1);
    enter(11,6,campaign);
    selected=0;
    enter(11,10,campaign);
    native=0;
    enter(36,-1,boot);
    enter(10,36,title);
    CHECK(jobs==2 && titles==1 && openings==1 && campaigns==3);
    return viewer_transition_result();
}
