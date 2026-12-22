/* Packet-level CPU translucent drawer: the view getters are controlled
 * inputs. Matrix upload, weighted vertices, strip scan, sort and cleanup
 * are the real game code. */
#include "common.h"
static unsigned cases,failures;
static void check(int ok) { ++cases; failures+=!ok; }
void RhView_GetViewScreenMatrix(void *v) {
    float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,8,9,0,1};
    __builtin_memcpy(v,m,64);
}
s32 RhView_GetClipZ(f32 *n,f32 *f) { *n=1; *f=64; return 1; }
s32 RhView_GetFogParameter(f32 *n,f32 *f,f32 *a,f32 *b,u8 *color) {
    *n=0;*f=4;*a=0;*b=0;__builtin_memset(color,0,4);return 1;
}
static _Alignas(16) u32 cmds[16*4],ind[20],shared[40],out[88];
static _Alignas(16) f32 a[]={1,0,0,0,0,1,0,0,0,0,1,0,20,30,0,1};
static _Alignas(16) f32 b[]={1,0,0,0,0,1,0,0,0,0,1,0,24,32,2,1};
static void ref(unsigned q,u32 *data,u32 count,u32 mode) {
    cmds[4*q]=0x30000000u|count;cmds[4*q+1]=(u32)data;cmds[4*q+3]=mode;
}
static void strips(void) {
    ind[0]=shared[0]=0x1234;ind[1]=shared[1]=3;
    ind[4]=8; shared[3]=0x8000;
    for(int i=0;i<3;i++) {
        s16 *p=(void *)((u8 *)ind+24+18*i);
        p[0]=1024;p[1]=2048;p[6]=i;p[7]=2*i;p[8]=20+i;
        p=(void *)((u8 *)shared+20+42*i);
        p[0]=512;p[1]=3072;p[2]=2;
        for(int j=0;j<2;j++) {
            s16 *w=p+3+9*j;
            w[0]=j?12:8;w[1]=2048;w[6]=i;w[7]=i;w[8]=i+2;
        }
    }
    /* Two matrix uploads, a retained material tag, a colour, and two strips. */
    ref(0,(u32 *)a,4,0x4008);ref(1,(u32 *)b,4,0x400c);
    cmds[8]=0x10000008;
    cmds[44]=0x10000003;
    float colors[8]={2,4,6,0,8,12,16,128};
    __builtin_memcpy(cmds+48,colors,sizeof(colors));
}
static _Alignas(16) u32 stream[18*4];
static void run(void) {
    strips();
    __builtin_memcpy(stream,cmds,15*16);
    stream[60]=0x30000005;stream[61]=(u32)ind;
    stream[64]=0x3000000a;stream[65]=(u32)shared;
    __builtin_memset(out,0xdf,sizeof(out));
    u8 *base=(u8 *)out;
    check(RhModelCpu_DrawAlpha(base,(s32)stream,17*16,1)==base+48+256);
    check(out[0]==0x10000002 && out[8]==0x73 && out[76]==0xdfdfdfdf);
    for(int strip=0;strip<2;strip++) {
        u32 *p=(void *)(base+48+128*strip);
        check(p[0]==(strip?0x10000000:0x30000008));
        check(p[1]==(strip?0:(u32)(stream+12)));
        check(p[31]==(strip?22:5));
        for(int i=0;i<3;i++) {
            u32 *v=p+12+6*i;
            check(((float *)v)[0]==(strip?0.25f:0.125f));
            check(((float *)v)[1]==(strip?0.5f:0.75f));
            check(v[2]==0x800e0a06 && ((float *)v)[3]==1.0f);
            check((u16)v[4]==(strip?28+i:30+i)*16);
            check((v[4]>>16)==(strip?39+2*i:40+i)*16);
            check(v[5]==(0xbf000000u+(strip?20+i:3+i)));
        }
    }
    /* Fail closed on an incomplete command, overlong strip and invalid matrix. */
    check(!lRhModelCpu_TraceDynamicBlock(base,(s32)(stream+8),32));
    ind[1]=4;check(!lRhModelCpu_TraceStaticBlock((s32)base,(u32)ind,sizeof(ind)));ind[1]=3;
    shared[6]=0xffff; /* first vertex claims more weights than fit in the block */
    check(!lRhModelCpu_TraceStaticBlock((s32)base,(u32)shared,sizeof(shared)));
    stream[3]=0x43ff;check(!lRhModelCpu_TraceDynamicBlock(base,(s32)stream,16));
}
__attribute__((noinline)) int dotr_model_alpha_result(void) { return !!failures; }
#ifdef DOTR_ALPHA_RETAIL
#include "alpha_oracle.h"
extern u8 alpha_rh0[];
static void retail(void) {
    enum { N=sizeof(triangles)/sizeof(*triangles) };
    static _Alignas(16) u8 dyn[0xf0],draw[64+128*N],matrix[128];
    unsigned matched[N]={0},last=0;
    float world[]={1.f/32,0,0,0,0,1.f/32,0,0,0,0,1.f/32,0,1024,1024,1024,1};
    __builtin_memcpy(matrix+16,world,64);
    check(RhModel_BindAddress(alpha_rh0));
    __builtin_memcpy(dyn,alpha_rh0+*(u32 *)(alpha_rh0+0x28),sizeof(dyn));
    lRhModel_DynamicAddressBind(alpha_rh0,matrix,dyn,1);
    check(*(u32 *)(dyn+0xd4)==(u32)(matrix+16));
    __builtin_memset(draw,0xad,sizeof(draw));
    check(RhModelCpu_DrawAlpha(draw,(s32)dyn,sizeof(dyn),0)==draw+48+128*N);
    check(draw[48+128*N]==0xad);
    for(int i=0;i<N;i++) {
        u32 *p=(void *)(draw+48+128*i);
        check(p[0]==(i?0x10000000:0x30000008));
        unsigned key=p[31],z[3],xy[3];check(key>=last);last=key;
        for(int j=0;j<3;j++) {xy[j]=p[16+6*j];z[j]=p[17+6*j]&0xffffff;}
        check(key==(z[0]>z[1]?(z[0]>z[2]?z[0]:z[2]):(z[1]>z[2]?z[1]:z[2])));
        int k;
        for(k=0;k<N;k++) {
            const u32 *t=triangles[k];
            if(!matched[k] && t[0]==xy[0] && t[1]==z[0] && t[2]==xy[1] &&
               t[3]==z[1] && t[4]==xy[2] && t[5]==z[2]) {matched[k]=1;break;}
        }
        check(k<N);
    }
}
#endif
int main(void) {
    run();
#ifdef DOTR_ALPHA_RETAIL
    retail();
#endif
    return dotr_model_alpha_result();
}
