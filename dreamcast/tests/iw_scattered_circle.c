/* Exercise the actual b850 entry body, resident projection, effect math and
 * ExSortPrim. Only the view, VIF storage and idle GS register state are fixtures. */
#include "mod/b850.c"

static volatile u32 cases, failures, packets, first_line;
#define CHECK(x) do { if (!(x)) { if (!failures) first_line=__LINE__; ++failures; } } while (0)
static const u64 poison=0xa5a5a5a5a5a5a5a5ULL;
static _Alignas(16) u64 stream[42*72+4];
static u64 *cursor;
static f32 camera[16];
_Alignas(16) u64 gsRegisterSets[2][7][2];

void RhView_GetWorldScreenMatrix(void *out) { __builtin_memcpy(out,camera,64); }
s32 RhBase_GetVifPacketArea(void) { return (s32)cursor; }
void RhBase_SetVifPacketArea(s32 p) { cursor=(u64 *)p; }
void RhBase_GetZBufInfo(void *out) { (void)out; CHECK(0); }

static float tri(int degrees) {
    int d=(degrees%360+360)%360;
    return (d<90 ? d : d<270 ? 180-d : d-360)/64.0f;
}

static u32 bits(f32 f) { u32 u; __builtin_memcpy(&u,&f,4); return u; }

static void one(int which) {
    struct { u32 tag; void *next; } slots[16]={0};
    struct { void *slots; u32 pad[2]; s32 shift; } ot={slots,{0,0},4};
    void *previous[16];
    static _Alignas(16) IWCircleScene scene;
    IWCircleAnim a={0};
    struct { u64 before[2]; IWCirclePacket p; u64 after[2]; } source;
    u64 texture[12]={0};
    const u32 color[]={0x78463412,0xefbc9a21};
    u64 clamp;
    unsigned good=0, seen=0;
    __builtin_memset(stream,0xa5,sizeof(stream)); cursor=stream+2;
    __builtin_memset(&source,0xa5,sizeof(source));
    __builtin_memset(&scene,0,sizeof(scene));
    texture[6]=0x1122334455667788ULL;
    gsRegisterSets[0][4][0]=0x31415926; gsRegisterSets[0][4][1]=8;
    scene.texture=texture; scene.ot=(s32)&ot;
    for (int j=0;j<16;++j) previous[j]=slots[j].next=&slots[j];
    for (int j=0;j<=90;++j) scene.sine[j]=j/64.0f;
    scene.u=which==1?-3:7; scene.v=31; scene.height=14; scene.width=19;
    scene.repeats=which==0?1:which==4?-1:0;
    a.angle=which==0?353:-11; a.radius=16; a.width=8;
    a.x=which==2?0:which==3?-100:96; a.y=40; a.z=120;
    a.rotation[1]=which==1?0x4000:0;
    __builtin_memcpy(a.outer,&color[0],4); __builtin_memcpy(a.inner,&color[1],4);
    camera[0]=camera[5]=camera[10]=camera[15]=1; camera[11]=1/32.0f;
    clamp=0xfbULL|((u64)scene.u<<14)|((u64)31<<24)|((u64)44<<34);
    func_01E006E0_b850(&scene,&a,&source.p);

    /* Enumerate independent radial points; use scalar camera projection and
     * the documented XYZ/Q and GIF-payload layouts, no resident draw helpers. */
    for (int sec=0;sec<36;++sec) {
        u64 want[4][3]; float w[4]; int visible=1;
        for (int j=0;j<4;++j) {
            int deg=a.angle+(sec+(j&1))*10, radius=j<2?24:16;
            float lx=radius*tri(deg+90), lz=radius*tri(deg);
            float x=a.x+(a.rotation[1]?lz:lx), z=a.z+(a.rotation[1]?-lx:lz);
            w[j]=1+z/32; float q=1/w[j], xp=x*q, yp=a.y*q, zp=z*q;
            if (xp<0 || xp>4095 || yp<0 || yp>4095 || zp<1 || zp>16777215) { visible=0; continue; }
            want[j][0]=color[j/2]|((u64)bits(q)<<32);
            want[j][1]=bits(((j&1)?0.25f:0.0f)/w[j])|
                ((u64)bits((float)(j<2?31:45)/256/w[j])<<32);
            want[j][2]=(u16)(16*xp)|((u64)(u16)(16*yp)<<16)|((u64)(u32)zp<<32);
        }
        if (!visible) continue;
        ++good;
        for (int rep=0;rep<=scene.repeats;++rep) {
            u64 *p=stream+2+seen*42;
            unsigned bucket=(unsigned)((w[0]+w[1]+w[2]+w[3])/4);
            CHECK(p[0]==(((u64)(u32)previous[bucket]<<32)|0x10000014));
            previous[bucket]=p;
            CHECK(p[1]==0x5100001411000000ULL && p[2]==0x1000000000008013ULL && p[3]==14);
            CHECK(p[4]==0x5c && p[5]==0 && p[6]==0x5000d && p[7]==0x47);
            CHECK(p[8]==0x8000000048ULL && p[9]==0x42);
            CHECK(p[10]==texture[6] && p[11]==6 && p[12]==0x60 && p[13]==0x14);
            CHECK(p[14]==clamp && p[15]==8);
            for (int j=0;j<4;++j) {
                u64 *v=p+16+6*j;
                CHECK(v[0]==want[j][0] && v[1]==1);
                CHECK(v[2]==want[j][1] && v[3]==2);
                CHECK(v[4]==want[j][2] && v[5]==4);
            }
            CHECK(p[40]==0x31415926 && p[41]==8);
            ++seen;
        }
    }
    CHECK(which==2 ? good>0 && good<36 : which==3 ? good==0 : good==36);
    CHECK(cursor==stream+2+42*seen);
    for (unsigned j=0;j<16;++j) CHECK(previous[j]==slots[j].next);
    CHECK(stream[0]==poison && stream[1]==poison && *cursor==poison);
    CHECK(source.before[0]==poison && source.before[1]==poison && source.after[0]==poison && source.after[1]==poison);
    packets+=seen; ++cases;
}

__attribute__((noinline)) int iw_scattered_result(void) { return failures!=0; }
int main(void) {
    for (int which=0;which<5;++which) one(which);
    return iw_scattered_result();
}
