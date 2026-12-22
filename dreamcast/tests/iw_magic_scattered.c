/* Compare the two real magic-ring draws against a scalar projection of their
 * inner and raised outer boundaries. The fixtures supply only view and VIF/GS storage. */
#ifdef IW_MAGIC_B749_TEST
#include "mod/b749.c"
#define magic_draw func_01E01420_b749
#else
#include "mod/b193.c"
#define magic_draw func_01E01D70_b193
#endif

static volatile unsigned fails,first_line,cases,packets;
#define CHECK(e) do { if (!(e)) { if (!fails) first_line=__LINE__; ++fails; } } while (0)
static u64 *next;
static _Alignas(16) u64 words[42*72+4];
_Alignas(16) u64 gsRegisterSets[2][7][2];
void RhView_GetWorldScreenMatrix(void *p) {
    static const f32 m[16]={1,0,0,0, 0,1,0,0, 0,0,1,1/32.0f, 0,0,0,1};
    __builtin_memcpy(p,m,64);
}
s32 RhBase_GetVifPacketArea(void) { return (s32)next; }
void RhBase_SetVifPacketArea(s32 p) { next=(void *)p; }
void RhBase_GetZBufInfo(void *p) { (void)p; CHECK(0); }
static f32 wave(int a) {
    a=(a%360+360)%360;
    return (a<=90 ? a : a<=270 ? 180-a : a-360)/64.0f;
}
static u32 as_bits(f32 f) { u32 u; __builtin_memcpy(&u,&f,4); return u; }

static void run(unsigned c,s32 mode,u64 alpha,int quarter,int reps,float cx,float cy) {
    static MagicSceneIW scene;
    MagicAnimIW a={0};
    struct { u64 pre[2]; MagicPacketIW packet; u64 post[2]; } guard;
    struct { u32 tag; void *next; } bucket[16]={0};
    struct { void *slots; u32 pad[2]; s32 shift; } ot={bucket,{0,0},4};
    void *prior[16]={0};
    u64 tex[9]={0};
    const u32 colors[]={0xe1346a91,0x7fd3891e};
    const u64 poison=0xa7a7a7a7a7a7a7a7ULL;
    int visible=0, count=0;
    scene.center[0]=cx; scene.center[1]=cy; scene.center[2]=113.25f;
    scene.u=9; scene.v=-1; scene.height=11; scene.width=5;
    scene.repeats=reps; scene.ot=(s32)&ot; scene.texture=tex; tex[6]=0x784561236A5CULL;
    for (int i=0;i<=90;++i) scene.sine[i]=i/64.0f;
    a.radius=8.5f; a.width=3.25f; a.height=6.75f; a.angle=-7;
    a.rotation[0]=quarter?0x4000:0;
    __builtin_memcpy(a.outer,&colors[0],4);
    __builtin_memcpy(a.inner,&colors[1],4);
    __builtin_memset(&guard,0xa7,sizeof(guard)); __builtin_memset(words,0xa7,sizeof(words));
    next=words+2; gsRegisterSets[0][4][0]=0x66778899; gsRegisterSets[0][4][1]=8;
    magic_draw(&scene,&a,&guard.packet,mode);
    CHECK(guard.packet.material[0]==alpha && guard.packet.count==12);
    for (int sector=0;sector<36;++sector) {
        u64 value[4][3]; f32 w[4]; int admit=1;
        for (int j=0;j<4;++j) {
            float r=j<2?11.75f:8.5f, elevation=j<2?6.75f:0;
            int deg=-7+(sector+(j&1))*10;
            float radial=r*wave(deg);
            float x=cx+r*wave(deg+90);
            float y=cy+(quarter?-radial:elevation);
            float z=113.25f+(quarter?elevation:radial);
            w[j]=1+z/32; float q=1/w[j];
            if (x<0 || y<0) { admit=0; continue; }
            value[j][0]=colors[j/2]|((u64)as_bits(q)<<32);
            value[j][1]=as_bits((j&1?0.25f:0)/w[j])|((u64)as_bits((j<2?-1.0f:10.0f)/256/w[j])<<32);
            value[j][2]=(u16)((x*q)*16)|((u64)(u16)((y*q)*16)<<16)|((u64)(u32)(z*q)<<32);
        }
        if (!admit) continue;
        ++visible;
        for (int i=0;i<=reps;++i) {
            unsigned zsort=(unsigned)((w[0]+w[1]+w[2]+w[3])/4);
            u64 *p=words+2+42*count++;
            CHECK(p[0]==(((u64)(u32)prior[zsort]<<32)|0x10000014)); prior[zsort]=p;
            CHECK(p[1]==0x5100001411000000ULL && p[2]==0x1000000000008013ULL && p[3]==14);
            CHECK(p[4]==0x5c && !p[5] && p[6]==0x5000d && p[7]==0x47);
            CHECK(p[8]==alpha && p[9]==0x42 && p[10]==tex[6] && p[11]==6);
            CHECK(p[12]==0x60 && p[13]==0x14 && p[14]==0xffffffffff0240fbULL && p[15]==8);
            for (int j=0;j<4;++j) {
                const u64 *v=p+16+6*j;
                CHECK(v[0]==value[j][0] && v[1]==1);
                CHECK(v[2]==value[j][1] && v[3]==2);
                CHECK(v[4]==value[j][2] && v[5]==4);
            }
            CHECK(p[40]==0x66778899 && p[41]==8);
        }
    }
    CHECK(c==2 ? visible>0 && visible<36 : c==3 ? visible==0 : visible==36);
    CHECK(next==words+2+42*count && words[1]==poison && *next==poison);
    CHECK(guard.pre[0]==poison && guard.pre[1]==poison && guard.post[0]==poison && guard.post[1]==poison);
    for (int i=0;i<16;++i) CHECK(bucket[i].next==prior[i]);
    packets+=count; ++cases;
}
__attribute__((noinline)) int magic_result(void) { return fails!=0; }
int main(void) {
    run(0,0x20,0x8000000048ULL,1,0,84.5f,32.25f); /* retail caller */
    run(1,0x0f,0x8000000042ULL,0,1,84.5f,32.25f); /* default blend */
    run(2,0x31,0x800000004cULL,1,0,1.5f,5.25f);  /* mixed clip */
    run(3,-16,0xfffffffffffffffcULL,0,0,-128,32);
    run(4,0x100000,0x8000000042ULL,0,-1,84,32);   /* truncate blend; zero copies */
    return magic_result();
}
