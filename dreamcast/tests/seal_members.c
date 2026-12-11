/* Run each real manager through retirement. The reference side decodes the
 * original draw into an independent list; the native side reads final TA
 * vertices back in submission order. The camera and device are controlled. */
#include "practice_seal.h"
#include "dreamcast/seal_draw.h"
#include <math.h>
extern int original_c518(void*,int),native_c518(void*,int),original_c533(void*,int),native_c533(void*,int);
enum { LIMIT=194 };
struct quad { unsigned id,alpha,xy[4]; float u[4],v[4]; };
static struct quad expected[LIMIT];
static unsigned n,card,seed,mode,tex,filter,blend,black;
static volatile unsigned errors,first,frames,quads,visited,peak;
#define CHECK(x) do{if(!(x)){if(!errors) first=__LINE__;errors++;}}while(0)
static _Alignas(32) unsigned char baseline[0x1430],candidate[0x1430],packets[40*1024];
static dotr_seal_capture_t capture;
static dotr_seal_materials_t mats;
static dotr_field_packet_buffer_t span={packets,sizeof packets,0};
static unsigned word(const void *p){unsigned v;memcpy(&v,p,4);return v;}

int LkInitTex2(int*out,int id){*out=id;return 0;}
void func_00195108(void*p,int bytes){memset(p,0,bytes);}
void func_0019A5B0(unsigned v){seed=v+7;}
int func_0019A5C8(void){seed=seed*1664525u+1013904223u;return seed>>8;}
int func_001A22C0(float v){return (int)v;}
int func_001A23B0(float v){return (int)v;}
void SzEffect_SetBlackOutForDuel(int x){black=x;}
int LkChange2D(void *p,float x,float y){(void)p;(void)x;(void)y;return 0;}
float RhMath_Sin(float a){return sinf(a);}
float RhMath_Cos(float a){return cosf(a);}
void RhGeom_GetRotXYZMatrix(float*m,int*r){m[0]=1+(r[0]&3)*0.125f;m[1]=(r[1]&3)*0.125f;}
void RhGeom_GetRotVectorMatrix(float*m,float*v,int a){(void)m;(void)v;(void)a;CHECK(0);}
void RhGeom_MulMatrixVector(float*d,float*m,float*v){
    d[0]=v[0]*m[0]-v[1]*m[1];d[1]=v[1]*m[0]+v[0]*m[1];d[2]=v[2];d[3]=1;}
int Ex3d_RotTransPers(float *p,void *cam,void *o,float*w){
    (void)cam; if(mode && p[0]>0.f)return 0;
    float x=fmaxf(-1400,fminf(1400,p[0])),y=fmaxf(-1400,fminf(1400,p[1]));
    uint32_t xy=(uint16_t)(int)(32768+16*x)|((unsigned)(uint16_t)(int)(32768+16*y)<<16);
    memcpy(o,&xy,4);memset((char*)o+4,0,3);*w=1;return 1;}
void *ExGetMyOT(void){return (void*)1;}
void ExAssignTexture(void*p,void*t,int f){(void)p;tex=(unsigned)t;filter=f;}
void ExAssignAlpha(void*p,uint64_t a){(void)p;blend=a;}
void ExAssignClamp(void*p,uint64_t c){(void)p;(void)c;}
void ExSortPrim(unsigned char *p,int ot,unsigned key){
    CHECK(ot==1 && key==0 && blend==0x48);
    unsigned uv=word(p+24),u=(uv&0x3fff)>>4,v=(uv>>16&0x3fff)>>4;
    unsigned id,w,h,x=0,y=0;
    if(tex==4 || tex==5){id=tex==4;w=128;h=64;}
    else if(tex==3){id=6+u/16+v/16*4;x=u;y=v;w=h=16;}
    else if(tex==15 && !filter){id=5;x=142;w=h=64;}
    else if(tex==15 && u==176){id=2;x=176;y=32;w=h=32;}
    else if(tex==15 && u==128){id=3;x=y=128;w=h=64;}
    else{CHECK(tex==15 && u==142);id=4;x=142;w=32;h=64;}
    if(!p[19])return;
    CHECK(n<LIMIT && id<22);if(n==LIMIT || id>=22)return;
    struct quad *q=expected+n++;q->id=id;q->alpha=p[19];visited|=1u<<id;
    for(unsigned i=0;i<4;i++){
        unsigned char *c=p+16+i*24;
        unsigned t=word(c+8);
        q->u[i]=((int)(t&0x3fff)/16.f-x)/w;q->v[i]=((int)(t>>16&0x3fff)/16.f-y)/h;
        q->xy[i]=word(c+16);
        CHECK(c[3]==q->alpha && (word(c+20)&0xffffff)==0xffffff);
        const unsigned r=id==3?128:id==2?(card==518?224:128):
                         id==4||id==5?(card==518?192:128):128;
        const unsigned g=id==3?0:id==2?224:id==4||id==5?(card==518?192:224):128;
        const unsigned b=id==3?0:id==2?(card==518?144:224):id==4||id==5?(card==518?128:224):128;
        CHECK(c[0]==r && c[1]==g && c[2]==b);
    }
}
static void verify(void){
    size_t at=0;unsigned id=~0u;
    for(unsigned i=n;i;i--){
        struct quad *q=expected+i-1;
        if(id!=q->id){CHECK(at+32<=span.bytes);if(at+32>span.bytes)return;
            CHECK(word(packets+at)==q->id+1);at+=32;id=q->id;}
        if(at+128>span.bytes){CHECK(0);return;}
        const pvr_vertex_t *v=(const void*)(packets+at);at+=128;
        for(unsigned j=0;j<4;j++){
            CHECK(v[j].x==(q->xy[j]&65535)/16.f-1536 && v[j].y==(q->xy[j]>>16)/16.f-1792);
            CHECK(v[j].u==q->u[j] && v[j].v==q->v[j] && v[j].z==0xffffff*0x1p-24f);
            CHECK(v[j].argb==((((q->alpha*255+64)>>7)<<24)|(id==3?0xff0000:0xffffff)));
            CHECK(v[j].flags==(j==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
        }
    }
    CHECK(at==span.bytes);if(peak<span.bytes)peak=span.bytes;quads+=n;
}
__attribute__((noinline)) void seal_done(void){__asm__ volatile("");}
int main(void){
    for(unsigned i=0;i<22;i++){unsigned id=i+1;memcpy(mats.header+i,&id,4);}
    for(int m=0;m<2;m++)for(mode=0;mode<2;mode++){
        card=m?533:518;unsigned rng=1;
        for(int t=0;t<=100;t++){
            n=0;span.bytes=0;seed=rng;black=999;
            int ref=(m?original_c533:original_c518)(baseline,t?-1:0);
            unsigned rnd=seed,b=black;seed=rng;black=999;
            CHECK(!dotr_seal_begin(&capture,&span,&mats,card,1536,1792));
            int res=(m?native_c533:native_c518)(candidate,t?-1:0);
            CHECK(!dotr_seal_finish(&capture,0));verify();
            CHECK(ref==res && seed==rnd && black==b);
            CHECK(!memcmp(candidate,baseline,m?0x1430:0x1330));
            rng=rnd;frames++;
            if(res==8){CHECK(t==(m?93:100));break;}
        }
    }
    /* A raw strip fits; its required header does not. Preserve the prefix
     * and permit a fresh owner after this failure or after invoke failure. */
    dotr_seal_point_t xy[4]={{0}};
    span.bytes=32;span.capacity=32+128;
    CHECK(!dotr_seal_begin(&capture,&span,&mats,518,0,0));
    dotr_practice_seal_quad(DOTR_SEAL_BOARD,0,128,xy);
    CHECK(dotr_seal_finish(&capture,0)==-ENOSPC && span.bytes==32);
    CHECK(!dotr_seal_begin(&capture,&span,&mats,533,0,0));
    CHECK(dotr_seal_begin(&capture,&span,&mats,533,0,0)==-EBUSY);
    CHECK(dotr_seal_finish(&capture,-EIO)==-EIO && span.bytes==32);
    seal_done();return 0;
}
