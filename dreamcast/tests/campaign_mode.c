/* Real TkCamp_Init/Data_Init/Screen_Init and Draw/Draw_Pipe/Clouds.
 * Capture service and primitive requests, not rendered polygons or live I/O. */
#include "common.h"
#include "campaign.h"

/* The comparison advances exactly one authored tick per call. */
int dotr_campaign_visual_ticks = 1;
unsigned dotr_stone_half;

extern s8 campaignHelpFlag;
extern u8 campaignCoord;
extern s16 CutSceneNumber;
extern u8 entry_record[332] __asm__("_campaignState");
extern u8 campaignPlaces[];
extern u16 campaignDeckChoiceSets[], campaignDeckChoices[];
static volatile u32 checks, failures, first_bad;
static int scene, modules, meshes, texts, music, coordinates, cameras, places, flags, menus;
static int polys, splines, mode, maps, stones, cursor_reads, cursor_writes, g4s;
static int depth, alpha, blue, white, final_packet;
static u8 live[0xffa0];
static void expect(int ok) {
    ++checks;
    if (!ok) { if (!failures) first_bad=checks; ++failures; }
}
void *SzData_GetData(s32 side) { expect(side==0); return live; }
void Ex3d_GetSurfaceC(f32 *a,f32 *b,f32 *c,f32 *out) {
    expect(a[1]==8.65f && b[1]==8.65f && c[1]==8.65f && out==campaignWork.groundPlane);
}
s32 SzView_SetCamera(s32 view,void *p,void *t) {
    ++cameras; expect(!view && p==campaignWork.cameraEye && t==campaignWork.cameraTarget);
    return 0;
}
void Taku_3D_2D_Set(s32 *x,s32 *y,s32 point) {
    f32 *p=(void *)point,*v=(void *)(campaignPlaces+places*52);
    expect(places<22 && p[0]==v[0] && p[1]==v[1]+8.65f && p[2]==v[2]);
    *x=places+100; *y=places+200; ++places;
}
void Taku_Coord_Set(u8 *p) { ++coordinates; expect(p==&campaignCoord); }
void Taku_spline_init(void) { ++splines; }
void Taku_Camp_3D_Poly_Init(void) { ++polys; }
void Taku_Camp_CINEMA_Init(s8 s) { expect(s==(scene && mode?2:3)); ++scene; }
s32 SzModel_SetDrawFlag(s32 slot,s32 on) { expect(slot==30+flags++ && !on); return 0; }
s32 SzGame_SetMenuNum(s32 slot,s32 value) { ++menus; expect(slot==11 && value==1); return 0; }
s32 SzModel_LoadMerge(s32 g,s32 set,s32 force) {
    ++meshes; expect(g==3 && set==(mode?0:4) && !force); return 0;
}
s32 SzText_LoadMerge(s32 set,s32 m) { ++texts; expect(set==10 && !m); return 0; }
s32 __wrap_SzEffect_LoadModule(s32 k,s32 n,s32 m,void *unused) {
    expect(!k && n==400+modules++ && !m && !unused); return 0;
}
s32 SzSound_PlayBGM(s32 n,s32 b) { ++music; expect(n==(mode==30?38:mode==20?34:24) && b==!!mode); return 0; }
/* Not valid edges for the three explicitly selected entry modes. */
s32 SzModel_IsModelLoading(s32 i) { (void)i; expect(0); return 0; }
s32 SzData_GetCurrentDeck(s32 s) { (void)s; expect(0); return 0; }
s32 SzData_GetLeader(s32 s,s32 d) { (void)s;(void)d;expect(0);return 0; }
s32 SzDuel_New2Xax(s32 n) { (void)n;expect(0);return 0; }
s32 SzModel_SetPos(s32 i,void *p) { (void)i;(void)p;expect(0);return 0; }
s32 SzModel_SetRot(s32 i,void *p) { (void)i;(void)p;expect(0);return 0; }
s32 SzModel_Load(s32 a,s32 b,s32 c,s32 d) { (void)a;(void)b;(void)c;(void)d;expect(0);return 0; }
s32 SzView_SetStraightLightColor(s32 a,s32 b,s32 c,void *d) { (void)a;(void)b;(void)c;(void)d;expect(0);return 0; }
void __wrap_SzEffect_SetIntensityOnly(s32 i,f32 f) { (void)i;(void)f;expect(0); }

s32 RhBase_GetVifPacketArea(void) { ++cursor_reads; return 0x20000; }
void RhBase_SetVifPacketArea(s32 cursor) { ++cursor_writes; final_packet=cursor; }
s32 Taku_Camp_3D(s32 packet) { ++maps; expect(packet==0x20000); return packet+32; }
s32 Taku_Camp_STONE(s32 packet) { ++stones; expect(packet==0x20000); return packet+48; }
s32 Taku_G4_Set(void *packet,void *src,s16 x,s16 y) {
    static const s16 xy[]={0,0,640,0,0,448,640,448};
    u8 *p=src;
    ++g4s; expect(!x && !y && ((int)packet==0x20020 || (int)packet==0x20030));
    for(int i=0;i<8;i++) expect(((s16*)p)[i]==xy[i]);
    for(int i=0;i<4;i++) expect(p[16+4*i]==white && p[17+4*i]==white &&
                                p[18+4*i]==blue && p[19+4*i]==alpha);
    expect(((s16 *)p)[17]==depth); return (s32)packet+64;
}
static void init(int m) {
    u8 *state=entry_record;
    /* Distinct preexisting save and help backup at startup. */
    mode=m; flags=modules=meshes=texts=scene=music=menus=places=polys=splines=cameras=coordinates=0;
    __builtin_memset(state,0,332); state[331]=0xa9; state[0x24]=1; state[0x26]=2;
    campaignHelpFlag=1;
    for (u32 i=0;i<sizeof live;i++) { live[i]=0; ((u8 *)GAME_DATA_COPY_ADDR)[i]=(u8)(i*23+7); }
    campaignMoveDone=1; practiceDuelFlag=2;
    TkCamp_Init(mode);
    expect(!campaignMoveDone && !campaignHelpFlag && !__builtin_memcmp(live,(void *)GAME_DATA_COPY_ADDR,sizeof live));
    expect(state[331]==(mode?0xa9:0) && *(s16 *)(state+0x3c)==1);
    expect(CutSceneNumber==(mode==20?11182:mode==30?12154:10020));
    expect(mode || (!practiceDuelFlag && campaignWork.cameraMode==1));
    expect(menus==1 && flags==2 && meshes==1 && texts==!mode && modules==5 && music==1 && scene==2);
    expect(cameras==2 && coordinates==1 && places==22 && polys==1 && splines==1);
    expect(campaignWork.cursorX==320 && campaignWork.cursorY==190 && campaignWork.nameTable==2);
    expect(campaignWork.leaderAlpha==128 && campaignWork.startingDeckSet==3);
    for (int i=0;i<3;i++) {
        int deck=(campaignDeckChoiceSets[3]>>(i*5))&31;
        expect(campaignWork.deckChoices[i]==deck && campaignWork.deckChoiceCards[i]==(campaignDeckChoices[deck*6]&1023));
    }
    for (int i=0;i<22;i++) expect(campaignWork.placeScreenX[i]==i+100 && campaignWork.placeScreenY[i]==i+200);
}
static void draw(int cut,int step,int state,int cover,int outstate,int outcover,int stone,int quad) {
    maps=stones=g4s=coordinates=cursor_reads=cursor_writes=0;
    CutSceneNumber=cut; campaignWork.eventStep=step;
    campaignWork.cloudState=state; campaignWork.cloudCover=cover;
    depth=(cut==0x2724 && step<6)?-10:0;
    alpha=outcover*128/4096; white=outstate>=30?255:0; blue=white?255:outstate>=20?0:32;
    TkCamp_Draw();
    expect(cursor_reads==1 && cursor_writes==1 && maps==!stone && stones==stone);
    expect(campaignWork.cloudState==outstate && campaignWork.cloudCover==outcover);
    expect(coordinates==(cut>=0x2710) && g4s==quad && final_packet==0x20000+(stone?48:32)+quad*64);
}
__attribute__((noinline)) int campaign_mode_result(void) { return failures!=0; }
int main(void) {
    init(0); init(20); init(30);
    campaignMoveDone=1; cursor_reads=cursor_writes=0; TkCamp_Draw(); expect(!cursor_reads && !cursor_writes);
    campaignMoveDone=0;
    draw(0,0,10,0,10,0,0,0);
    draw(0x2b98,1,10,0,10,1024,0,1); draw(0x2b98,2,10,3072,11,4096,1,1);
    draw(0x2b9a,8,20,256,21,0,1,0); draw(0x2b9a,9,22,3840,23,4096,0,0);
    draw(0x2724,5,30,3072,31,4096,1,1); draw(0x2724,6,32,32,33,0,1,1);
    return campaign_mode_result();
}
