#include "common.h"

static volatile unsigned cases, failures;
static _Alignas(16) u8 slot[0x200], expected[0x200];
static s32 side_seen, unit_seen, lookups, picked;
Obj_0031ABB0 *modelSlots[0x54];
s32 views[1];
DotrEffectState dotrEffectState;
s32 D_00293060[4];

/* Only the duel-board-to-model lookup is supplied by the fixture. */
s32 SzDuel_GetUnitModelID(s32 side, s32 unit) {
    side_seen=side; unit_seen=unit; ++lookups;
    return picked;
}

#ifdef DOTR_OBSERVE_MATRIX
static s32 received[4];
static void *destination;
void RhGeom_GetRotXYZMatrix(void *out, void *angles) {
    destination=out;
    __builtin_memcpy(received,angles,sizeof(received));
    for (int i=0;i<16;++i) ((f32 *)out)[i]=(f32)i;
}
#endif

static void model(void) {
    static const s32 modes[]={-1,0,1,2,3,4,255};
    const u8 external[6]={0,0xff,0x01,0x80,0x34,0x70};
    picked=0x53; modelSlots[picked]=(Obj_0031ABB0 *)slot;
    for(int src=0;src<5;++src) for(unsigned j=0;j<7;++j) {
        for(unsigned k=0;k<sizeof(slot);++k) slot[k]=(u8)(33*k+9);
        __builtin_memcpy(expected,slot,sizeof(slot));
        const u8 *p=src==0 ? NULL : src==1 ? external+1 : src==2 ? slot+0x12b :
            src==3 ? slot+0x12e : slot+0x1f8;
        if ((u32)modes[j]<4) expected[0x1f8]=(expected[0x1f8]&0xfc)|modes[j];
        u8 rgba[4]={0x80,0x80,0x80,0x80};
        if (p) __builtin_memcpy(rgba,src>=2 ? expected+(p-slot) : p,4);
        __builtin_memcpy(expected+0x12c,rgba,4);
        lookups=0;
        if (j==0) func_001F63E0(0x20a,p);
        else failures+=func_001F63F0(0x20a,modes[j],p)!=1;
        failures+=lookups!=1 || side_seen!=2 || unit_seen!=10;
        failures+=__builtin_memcmp(slot,expected,sizeof(slot))!=0;
        ++cases;
        u8 read[6]={0x11,0,0,0,0,0x22};
        failures+=func_001F64C0(0x20a,read+1)!=(expected[0x1f8]&3);
        failures+=__builtin_memcmp(read+1,rgba,4)!=0;
        failures+=func_001F6490(0x20a,read+1)!=1;
        effectTarget=0x20a;
        __builtin_memset(read+1,0,4);
        func_001F6480(read+1);
        failures+=__builtin_memcmp(read+1,rgba,4)!=0 || read[0]!=0x11 || read[5]!=0x22;
        failures+=SzModel_GetRgba(picked,NULL)!=(expected[0x1f8]&3);
        ++cases;
    }
    const s32 invalid[]={-1,0x300,0x0b,0x2ff};
    lookups=0;
    for(unsigned i=0;i<4;++i) {
        failures+=func_001F63F0(invalid[i],2,external)!=0 || lookups!=0;
        u8 read[4]={0}; effectTarget=invalid[i];
        failures+=func_001F6490(invalid[i],read)!=0;
        func_001F6480(read);
        failures+=lookups!=0 || __builtin_memcmp(read,"\x80\x80\x80\x80",4)!=0;
        ++cases;
    }
    const s32 badmodel[]={-1,0,0x54};
    for(unsigned i=0;i<3;++i) {
        picked=badmodel[i]; lookups=0;
        failures+=func_001F63F0(0,0,external)!=0 || lookups!=1;
        failures+=__builtin_memcmp(slot,expected,sizeof(slot))!=0;
        u8 read[4]={1,2,3,4};
        failures+=SzModel_GetRgba(picked,read)!=-1 || read[0]!=1 || read[3]!=4;
        failures+=func_001F64C0(0,read)!=-1 || __builtin_memcmp(read,"\x80\x80\x80\x80",4)!=0;
        ++cases;
    }
    const unsigned offsets[]={0x12b,0x12e,0x1f7};
    for(unsigned i=0;i<3;++i) {
        for(unsigned k=0;k<sizeof(slot);++k) slot[k]=expected[k]=(u8)(25*k+3);
        u8 color[4]; __builtin_memcpy(color,expected+0x12c,4);
        __builtin_memcpy(expected+offsets[i],color,4);
        failures+=SzModel_GetRgba(0x53,slot+offsets[i])!=(expected[0x1f8]&3);
        failures+=__builtin_memcmp(slot,expected,sizeof(slot))!=0;
        ++cases;
    }
}

static void camera(void) {
    const f32 ang[]={0.0f,1.57079637f,3.14159274f,-1.57079637f};
    const s32 steps[]={0,1,2,-1};
    struct {u32 pre; f32 m[16]; u32 post;} out;
    struct test_view {Vec4f vector; u8 pad[0x30]; s32 roll;} view={0};
    _Static_assert(__builtin_offsetof(struct test_view,roll)==0x40,"view roll offset");
    for (unsigned i=0;i<16;++i) out.m[i]=42;
    out.pre=0x12345678; out.post=0x87654321;
    func_00205C90(out.m);
    failures+=SzView_GetLookMatrix(-1,out.m)!=0 || SzView_GetLookMatrix(1,out.m)!=0;
    views[0]=(s32)&view;
    failures+=SzView_GetLookMatrix(0,NULL)!=0;
    for(unsigned i=0;i<16;++i) failures+=out.m[i]!=42;
    ++cases;
    for(unsigned y=0;y<4;++y) for(unsigned z=0;z<4;++z) {
        view.vector.y=ang[y]; view.vector.z=ang[z]; func_00205C90(out.m);
        int a=-steps[z], b=1-steps[y];
#ifdef DOTR_OBSERVE_MATRIX
        failures+=destination!=out.m || received[0]!=a*16384 || received[1]!=b*16384 ||
                  received[2]!=0 || received[3]!=0;
        for(unsigned i=0;i<16;++i) failures+=out.m[i]!=(f32)i;
#else
        const f32 sine[]={0,1,0,-1};
        f32 sx=sine[(unsigned)a&3], cx=sine[(unsigned)(a+1)&3];
        f32 sy=sine[(unsigned)b&3], cy=sine[(unsigned)(b+1)&3];
        f32 want[]={cy,0,-sy,0, sx*sy,cx,sx*cy,0, cx*sy,-sx,cx*cy,0, 0,0,0,1};
        for(unsigned i=0;i<16;++i) failures+=out.m[i]!=want[i];
        for(int r=-1;r<=1;++r) {
            view.roll=16384*r; func_00205CA0(out.m);
            for(unsigned row=0;row<4;++row) {
                failures+=out.m[row]!=(r ? -r*want[4+row] : want[row]);
                failures+=out.m[4+row]!=(r ? r*want[row] : want[4+row]);
                failures+=out.m[8+row]!=want[8+row] || out.m[12+row]!=want[12+row];
            }
            failures+=out.pre!=0x12345678 || out.post!=0x87654321;
            ++cases;
        }
#endif
        failures+=out.pre!=0x12345678 || out.post!=0x87654321;
        ++cases;
    }
}

#ifndef DOTR_OBSERVE_MATRIX
static void ring_angles(void) {
    static const s16 phases[]={0,-161,360,-720,32750,32767,-32768};
    _Alignas(4) f32 table[91];
    for(int i=0;i<=90;++i) table[i]=i+0.25f;
    for(unsigned p=0;p<sizeof(phases)/sizeof(phases[0]);++p) for(int i=0;i<18;++i)
    for(int end=0;end<2;++end) for(int cosine=0;cosine<2;++cosine) {
        s32 k=phases[p]+20*(i+end);
        /* Derive the signed argument independently of the C call-side cast. */
        int d=(k&65535)-((k&32768)?65536:0);
        d=((d+90*cosine)%360+360)%360;
        int ix=d%180; if(ix>90) ix=180-ix;
        f32 want=(ix+0.25f)*(d>=180?-1:1);
        failures+=func_00108030((s32)table,(s16)k,cosine)!=want;
        ++cases;
    }
}
static void direction_matrix(void) {
    /* The overlay's direction is a subrecord, not necessarily a C Vec4f. */
    static const f32 points[][4]={{3,4,0,37},{-3,4,0,-71},{0,4,3,12},{0,4,-3,-9}};
    for(int d=0;d<4;++d) for(int overlap=0;overlap<2;++overlap) {
        union { f32 words[28]; u8 bytes[112]; } data;
        __builtin_memset(&data,0x6b,sizeof(data));
        u8 *src=data.bytes+(overlap?17:81);
        __builtin_memcpy(src,points[d],16);
        f32 *m=data.words+4;
        failures+=func_00103C40(src,m)!=0;
        /* Original 0x1a6c00 takes asin(|up cross unit_direction|). */
        f32 x=points[d][2]/3, z=-points[d][0]/3, c=0.8f, s=0.6f;
        f32 want[]={c+(1-c)*x*x,z*s,(1-c)*x*z,0,
                    -z*s,c,x*s,0, (1-c)*x*z,-x*s,c+(1-c)*z*z,0, 0,0,0,1};
        for(unsigned i=0;i<16;++i) failures+=!(m[i]>=want[i]-0.0003f && m[i]<=want[i]+0.0003f);
        failures+=data.bytes[0]!=0x6b || data.bytes[80]!=0x6b;
        ++cases;
    }
}
static f32 screen_w;
static void unit_matrix(f32 *m) {
    for(unsigned i=0;i<16;++i) m[i]=i%5==0 ? 1.0f : 0.0f;
}
void RhView_GetWorldViewMatrix(void *out) { unit_matrix(out); }
void RhView_GetViewScreenMatrix(void *out) { unit_matrix(out); ((f32 *)out)[15]=screen_w; }
static void depth(void) {
    static const struct {f32 z,bias,w;u32 result;} samples[]={
        {16,1.5f,2,7},{0,2,1,0},{3,3,1,0},{-1,0,-1,0xfffff6},
        {4,0,0,0xfffff6},{16777216,0,1,0x01000000},
        {2164260864.0f,0,1,0x81000000},{4294967296.0f,0,1,0xffffffff}
    };
    for(unsigned i=0;i<sizeof(samples)/sizeof(samples[0]);++i) {
        f32 point[]={10,-10,samples[i].z,-99};
        screen_w=samples[i].w;
        u32 result=(u32)func_00205D10(point,samples[i].bias);
        failures+=result!=samples[i].result || point[3]!=1 || point[0]!=10 ||
                  point[1]!=-10 || point[2]!=samples[i].z;
        struct {u64 low:32,z:24,high:8;} packet={0x12345678,0x5a5a5a,0xe7};
        packet.z=result;
        failures+=packet.low!=0x12345678 || packet.high!=0xe7 ||
                  packet.z!=(samples[i].result&0xffffff);
        ++cases;
    }
}
#endif

__attribute__((noinline)) int dotr_model_view_result(void) { return failures!=0; }
int main(void) {
    model(); camera();
#ifndef DOTR_OBSERVE_MATRIX
    depth();
    ring_angles();
    direction_matrix();
#endif
    return dotr_model_view_result();
}
