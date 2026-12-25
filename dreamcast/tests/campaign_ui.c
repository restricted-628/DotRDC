/* Direct packet-list and save integrity checks. The simulator and KOS guest
   execute the same C; only the result reporting differs. */
#include "common.h"
#include "campaign.h"
#include "ui_refs.h"

int dotr_campaign_visual_ticks = 1;
unsigned dotr_stone_half;

extern void *campaignTextures[];
static volatile unsigned cases, failures, first_line;
#define CHECK(e) do { ++cases; if (!(e)) { if (!failures) first_line=__LINE__; ++failures; } } while (0)
#define GUARD 0x6b6b6b6b6b6b6b6bULL
static _Alignas(16) u64 stream[160], textures[16][12];
static _Alignas(16) u16 save[0x8078+2];
static const s16 points[8]={-33,4,29,8,-22,45,30,37};
struct source { s16 xy[8]; u8 rgba[16], mode, flag; s16 depth; u16 index; };

static u64 xyz(int x,int y,int z) {
    return (u16)((x+1728)*16) | ((u64)(u16)((y+1824)*16)<<16) |
        ((u64)((z-8)&0xffffff)<<32);
}
static u32 tex_uv(int u,int v) {
    return ((16*u+8)&0x3fff) | (((16*v+8)&0x3fff)<<16);
}
static u32 rgba(const u8 *p) {
    return (u32)p[0] | ((u32)p[1]<<8) | ((u32)p[2]<<16) | ((u32)p[3]<<24);
}
static u64 st(float s,float t) {
    float pair[2]={s,t}; u64 bits; __builtin_memcpy(&bits,pair,8); return bits;
}
static void header(const u64 *p,unsigned words,unsigned prim,u64 blend) {
    unsigned length=words/2-1;
    CHECK(p[0]==(0x10000000u|length));
    CHECK(p[1]==(((u64)(0x51000000u|length)<<32)|0x11000000));
    CHECK(p[2]==(0x1000000000008000ULL | (length-1)) && p[3]==14);
    CHECK(p[4]==prim && p[5]==0 && p[6]==0x5000d && p[7]==0x47);
    CHECK(p[8]==blend && p[9]==0x42);
}
static void tex(const u64 *p,unsigned t) {
    CHECK(p[10]==textures[t][6] && p[11]==6);
    CHECK(p[12]==textures[t][8] && p[13]==0x14);
}
static void prepare(struct source *s,unsigned index) {
    __builtin_memcpy(s->xy,points,sizeof(points));
    for (unsigned i=0;i<16;++i) s->rgba[i]=7+11*i;
    s->mode=1; s->flag=3; s->depth=-11; s->index=index;
}
static void pictures(void) {
    for(unsigned i=0;i<16;++i) {
        textures[i][6]=0x1122334455660000ULL+i;
        textures[i][8]=0x291b831422110000ULL+i;
        campaignTextures[i]=textures[i];
    }
    for(unsigned k=0;k<3;++k) {
        struct source q;
        __builtin_memset(stream,0x6b,sizeof(stream));
        u64 *p=stream+2;
        const s16 *r=atlas[k];
        int x=-19+41*(int)k,y=27-23*(int)k;
        prepare(&q,indices[k]);
        s32 end=Taku_Te_Set((s32)p,&q,x,y);
        header(p,24,0x156,0x8000000044ULL); tex(p,r[8]);
        CHECK(p[14]==(0x3f80000000000000ULL|rgba(q.rgba)) && p[15]==1);
        CHECK(((u32)p[16]&0x3fff3fff)==tex_uv(r[0],r[1]) && p[17]==3);
        CHECK(p[18]==xyz(x,y,q.depth) && p[19]==4);
        CHECK(((u32)p[20]&0x3fff3fff)==tex_uv(r[0]+r[2],r[1]+r[3]) && p[21]==3);
        CHECK(p[22]==xyz(x+r[2],y+r[3],q.depth) && p[23]==4);
        CHECK(end==(s32)(p+24) && stream[1]==GUARD && p[24]==GUARD);
        if(end!=(s32)(p+24)) continue;
        p=(u64 *)end;
        prepare(&q,indices[k+3]); r=atlas[k+3];
        s32 last=Taku_GT4_Set(p,&q,x,y,-11,19);
        header(p,38,0x5c,0x8000000044ULL); tex(p,r[8]);
        float ws=(r[2]-r[0]>256)?512:256, hs=(r[5]-r[1]>256)?512:256;
        for(unsigned v=0;v<4;++v) {
            u64 *pair=p+14+6*v;
            CHECK(pair[0]==(0x3f80000000000000ULL|rgba(q.rgba+4*v)) && pair[1]==1);
            CHECK(pair[2]==st((r[v*2]+0.5f)/ws,(r[v*2+1]+0.5f)/hs) && pair[3]==2);
            CHECK(pair[4]==xyz(points[v*2]+x-(v%2)*11,points[v*2+1]+y+(v%2)*19,q.depth) && pair[5]==4);
        }
        CHECK(last==(s32)(p+38) && p[38]==GUARD && stream[1]==GUARD);
    }
}
static void bars(int fade,int edge,int opacity) {
    __builtin_memset(stream,0x6b,sizeof(stream));
    u64 *p=stream+2;
    s32 end=Taku_Camp_CINEMA_CUT((s32)p,fade);
    for(unsigned n=0;n<2;++n,p+=26) {
        header(p,26,0x4c,fade?0x8000000042ULL:0x8000000044ULL);
        for(unsigned i=0;i<4;++i) {
            u32 color=(fade?0x808080:0) | ((u32)opacity<<24);
            int y=n?448-(i<2?edge:0):(i>=2?edge:0);
            CHECK(p[10+4*i]==(0x3f80000000000000ULL|color) && p[11+4*i]==1);
            CHECK(p[12+4*i]==xyz(i%2?640:0,y,0) && p[13+4*i]==4);
        }
    }
    CHECK(end==(s32)p && p[0]==GUARD && stream[1]==GUARD);
}
static void cinema(void) {
    for(int i=0;i<4;++i) {
        Taku_Camp_CINEMA_Init(i);
        CHECK(!campaignWork.cinemaState && campaignWork.cinemaMode==i);
        bars(0,i==3?244:64*i,128);
    }
    Taku_Camp_CINEMA_Init(1);
    campaignWork.cinemaState=1; campaignWork.cinemaMode=0;
    campaignWork.windowOpen=1; bars(0,64,128);
    CHECK(campaignWork.cinemaState==1 && campaignWork.cinemaCut[0]==64);
    campaignWork.windowOpen=0;
    for(int i=1;i<=8;++i) bars(0,64-8*i,128);
    CHECK(campaignWork.cinemaState==2 && !campaignWork.cinemaCut[0]);
    Taku_Camp_CINEMA_Init(0); campaignWork.cinemaState=1;
    for(int i=1;i<=8;++i) bars(1,0,i<8?32*i:255);
    CHECK(!campaignWork.cinemaState && campaignWork.cinemaMode==1);
}
static void checksum(void) {
    u16 *p=save+1;
    save[0]=0x6451; save[0x8079]=0x7335;
    for(unsigned i=0;i<0x8078;++i) p[i]=0;
    p[0]=0x1001; p[0x4002]=0x5ad4; p[0x8077]=0xb3f0;
    const u16 valid=0x4c6b^0x1001^0x5ad4^0xb3f0;
    p[1]=valid;
    CHECK(LkCheckData(p)==1 && p[1]==valid);
    p[0x8077]^=0x4000;
    CHECK(LkCheckData(p)==0 && p[1]==(u16)(valid^0x4000));
    CHECK(LkCheckData(p)==1);
    p[1]^=0x3456;
    CHECK(LkCheckData(p)==0 && p[1]==(u16)(valid^0x4000));
    for(unsigned i=0;i<0x8078;++i) {
        u16 expected=i==0?0x1001:i==1?(u16)(valid^0x4000):i==0x4002?0x5ad4:i==0x8077?0xf3f0:0;
        if(p[i]!=expected) { CHECK(0); break; }
    }
    CHECK(save[0]==0x6451 && save[0x8079]==0x7335);
}
__attribute__((noinline)) int dotr_campaign_ui_result(void) { return failures!=0; }
int main(void) {
    pictures(); cinema(); checksum();
#ifdef DOTR_CAMPAIGN_UI_DISC
    extern int printf(const char *,...);
    printf("DOTR campaign-ui %s cases=%u failures=%u\n", failures?"FAIL":"PASS",cases,failures);
    if(failures) printf("DOTR campaign-ui first_failed_line=%u\n",first_line);
#endif
    return dotr_campaign_ui_result();
}
