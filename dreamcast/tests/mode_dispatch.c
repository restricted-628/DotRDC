/* The title's actual dispatcher, title bookkeeping, options, and slot init.
   Texture/model/sound requests and the blocking movie are captured calls. */
#include "common.h"
#include "dispatch_oracle.h"
extern u8 game_bytes[] __asm__("_gameState");
extern u8 bIndex, DeveloperMode, slotReels[];
static volatile unsigned checks, failures, first_line;
#define CHECK(e) do { ++checks; if(!(e)){ if(!failures) first_line=__LINE__; ++failures; } } while(0)
static int env_on;
static unsigned queries,movies,loads,merges,sounds,drawflags,slot_starts;
static int text[8];
static char path[128];
static int unexpected_count;
int dispatch_unexpected(void) { ++unexpected_count; CHECK(0); return 0; }
u8 *dotr_disc_env(const char *key) {
    ++queries; CHECK(!__builtin_strcmp(key,"MOVIE"));
    return env_on?(u8 *)"test/movie-assets":NULL;
}
s32 SzGame_PlayMovie(u8 *s,s32 a,s32 b) {
    ++movies;
    CHECK(a==1 && b==1 && __builtin_strlen((char *)s)<sizeof(path));
    __builtin_strncpy(path,(char *)s,sizeof(path)-1);
    return 0;
}
s32 SzText_LoadMerge(s32 set,s32 mode) {
    CHECK(loads<8 && mode==0); if(loads<8) text[loads++]=set; return 1;
}
s32 SzModel_LoadMerge(s32 group,s32 set,s32 force) {
    ++merges; CHECK(group==5 && set==3 && force==1); return 1;
}
s32 SzSound_TransferSEGrp(s32 chan,s32 group,s32 force) {
    ++sounds; CHECK(!chan && !group && !force); return 1;
}
s32 SzModel_SetDrawFlag(s32 index,s32 on) {
    /* The real title leaf first hides every slot, then shows slots 34..73. */
    CHECK(index==(drawflags<84?(int)drawflags:(int)drawflags-50) && on==(drawflags>=84));
    ++drawflags; return 1;
}
s32 SzSound_PlaySE(s32 chan,s32 sound) {
    ++slot_starts; CHECK(!chan && sound==30); return 1;
}
static int stereo;
s32 SzSound_SetOutput(s32 on) { stereo=on; return 1; }
static void clear_log(void) {
    queries=movies=loads=merges=sounds=drawflags=slot_starts=0; path[0]=0;
}
static u32 getword(unsigned offset) {
    u32 v; __builtin_memcpy(&v,game_bytes+offset,4); return v;
}
static void init(void) {
    for(unsigned i=0;i<2;++i) {
        __builtin_memset(game_bytes,0xa5,0x230);
        bIndex=i?0x8e:0x27; stereo=-1;
        SzGame_Init();
        CHECK(&bIndex==game_bytes+0x230 && bIndex==(i?0x8e:0x27));
        CHECK(!__builtin_memcmp(game_bytes,retail_init,0x230));
        CHECK(!SzData_GetOption(0,0) && !SzData_GetOption(0,1) && SzData_GetOption(0,2)==1 && stereo==1);
    }
}
static void title(int env,int menu,int before,int after,int play) {
    clear_log(); env_on=env; CHECK(bIndex==before);
    SzGame_SetMenuNum(10,menu);
    for(int i=0;i<4;++i) game_bytes[0x224+i]=0x55;
    SzGame_ModeInit(10);
    CHECK(queries==(unsigned)(1+play) && movies==(unsigned)play && bIndex==after);
    CHECK(!play || !__builtin_strcmp(path,retail_paths[before]));
    CHECK(loads==2 && text[0]==11 && text[1]==15 && merges==1 && sounds==1 && !slot_starts);
    CHECK(drawflags==124 && SzGame_GetMenuNum(10)==menu);
    CHECK(getword(0x224)==(menu<2?0x80000000u:0x55555555u));
    if(menu<2) CHECK(!getword(8) && getword(0x160)==2 && (game_bytes[0x22c]&3)==1 && (game_bytes[0x22f]&2));
}
static void slot(int dev) {
    clear_log(); SzGame_SetMenuNum(15,dev);
    /* Prepared campaign result with three authored reels, no shuffle. */
    dotr_campaign_work[0]=2; dotr_campaign_work[1]=1;
    SzGame_ModeInit(15);
    CHECK(!SzGame_GetMenuNum(15) && DeveloperMode==dev);
    CHECK(loads==(dev?4u:3u) && text[0]==11 && text[1]==12 && text[2]==17 && (!dev || text[3]==0));
    CHECK(!drawflags && !movies && !merges && !sounds && !queries);
    CHECK(slotReels[0]==(dev?0:1) && slot_starts==(dev?0u:1u));
    if(dev) CHECK(dotr_campaign_work[0]==16 && ((u16 *)(dotr_campaign_work+8))[8]==820);
}
__attribute__((noinline)) int mode_dispatch_result(void) { return failures!=0; }
int main(void) {
    init();
    bIndex=0; title(1,0,0,1,1); SzGame_Init(); title(1,0,1,0,1);
    title(0,0,0,0,0); title(1,1,0,0,0); title(1,2,0,0,0);
    slot(0); slot(1);
    clear_log(); SzGame_ModeInit(16);
    CHECK(!loads && !drawflags && !movies && !merges && !sounds && !queries && !slot_starts && !unexpected_count);
    return mode_dispatch_result();
}
