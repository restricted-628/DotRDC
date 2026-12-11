/* Full member scheduler calls, with controlled world/camera and target positions.
 * Compare all initialized draw fields, group boundaries, work bytes and RNG. */
#include "dreamcast/homing_draw.h"
#include "practice_homing.h"
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <errno.h>

extern int original_c509(void*,int),native_c509(void*,int),original_c547(void*,int),native_c547(void*,int);
static volatile unsigned cases,ticks,total,groups,materials,errors,first;
static unsigned tick,scene,rng,hash,tex,blend,count,inside;
static volatile unsigned beyond_sheet13;
static _Alignas(32) unsigned char work[0x1610];
struct record {unsigned hash,count,rng,workhash; int result;};
static struct record ref[190];
static void check(int x,int line){if(!x){if(!errors) first=line;errors++;}}
#define CHECK(x) check((x),__LINE__)
static void fold(unsigned v){hash=(hash^v)*16777619u;}
static unsigned statehash(void){unsigned h=0;for(unsigned i=0;i<sizeof(work);++i) h=(h^work[i])*16777619u;return h;}

/* Feed both rooted members through the same final renderer. Headers here
 * carry sentinel identities; the packet vertices and order are production. */
extern void packet_quad(unsigned,unsigned,const dotr_homing_quad_t *);
extern void packet_group(int);
static int presenting;
static dotr_homing_capture_t capture;
static dotr_practice_c557_materials_t common;
static pvr_poly_hdr_t numeral;
static dotr_homing_materials_t mats={.common=&common,.numeral=&numeral};
static _Alignas(32) uint8_t packets[80*1024];
static dotr_field_packet_buffer_t span={packets,sizeof(packets),0};
static unsigned peak_bytes, frame_errors;
static unsigned ref_packets[190], emitted_packets, readback;
struct event {unsigned key,group,xy[4];};
static struct event visible[DOTR_HOMING_QUADS];
static unsigned event_count,group_number;
static unsigned digest_xy(unsigned h,unsigned v){return (h^v)*16777619u;}
static unsigned expected_order(void){
    unsigned idx[DOTR_HOMING_QUADS],h=123;
    for(unsigned i=0;i<event_count;i++){
        unsigned j=i;struct event *e=visible+i;
        while(j){
            struct event *prior=visible+idx[j-1];
            if(e->key<prior->key || (e->key==prior->key && e->group && e->group==prior->group))break;
            idx[j]=idx[j-1];j--;
        }
        idx[j]=i;
    }
    for(unsigned i=0;i<event_count;i++)
        for(unsigned j=0;j<4;j++)h=digest_xy(h,visible[idx[i]].xy[j]);
    return h;
}
static unsigned packet_order(void){
    unsigned h=123;size_t at=0;unsigned header=0,taps=0;
    const pvr_vertex_t *first_tap=NULL;
    while(at<span.bytes){
        const unsigned char *p=packets+at;
        unsigned cmd;memcpy(&cmd,p,4);
        if(!cmd){ /* Controlled SH4DER cover, never part of an authored draw. */
            at+=sizeof(common.invert);continue;
        }
        if(cmd>=1 && cmd<=33){
            if(cmd==1) CHECK(header==33 && taps==8);
            if(header==33) CHECK(cmd==1);
            if(cmd==33){taps=0;first_tap=NULL;}
            header=cmd;at+=sizeof(pvr_poly_hdr_t);continue;
        }
        if(cmd!=PVR_CMD_VERTEX || !header || span.bytes-at<4*sizeof(pvr_vertex_t)){
            CHECK(0);return 0;
        }
        const pvr_vertex_t *v=(const void *)p;
        if(header==33){if(!taps)first_tap=v;taps++;}
        for(unsigned i=0;i<4;i++){
            CHECK(v[i].flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
            CHECK(isfinite(v[i].z) && v[i].z>0);
            unsigned x=(unsigned)((v[i].x+1536)*16),y=(unsigned)((v[i].y+1792)*16);
            if(header==1 && first_tap) for(unsigned j=0;j<8;j++){
                static const int dx[]={7,7,-8,-8,6,6,-7,-7};
                static const int dy[]={6,-7,6,-7,7,-8,7,-8};
                const pvr_vertex_t *sample=first_tap+4*j+i;
                CHECK(sample->x==v[i].x && sample->y==v[i].y && sample->z==v[i].z &&
                      sample->u==v[i].u+dx[j]/1024.f && sample->v==v[i].v+dy[j]/1024.f);
            }
            if(header!=33) h=digest_xy(h,(x&65535)|(y<<16));
        }
        at+=4*sizeof(*v);emitted_packets++;
    }
    CHECK(at==span.bytes);return h;
}
static void tag(pvr_poly_hdr_t *h,unsigned n){memcpy(h,&n,4);}
static void tag_materials(void){
    tag(&mats.hit_mask,33);
    tag(&mats.hit,1);tag(&mats.trail,2);tag(&numeral,3);tag(&common.flame,4);
    for(unsigned i=0;i<16;i++)tag(common.motes+i,5+i);
    for(unsigned i=0;i<2;i++)tag(mats.extra_burst+i,21+i);
    for(unsigned i=0;i<10;i++)tag(mats.radial+i,23+i);
}
void dotr_practice_homing_trail_group(int begin) {
    if(presenting) packet_group(begin);
    if(begin)group_number++;
    CHECK(inside!=(unsigned)begin); inside=begin;
    fold(begin?0xee11:0xee22); groups+=begin;
}
void dotr_practice_homing_quad(unsigned k,unsigned key,const dotr_homing_quad_t *q){
    CHECK(k<DOTR_HOMING_MATERIAL_COUNT); CHECK(inside==(k==DOTR_HOMING_TRAIL));
    if(presenting) packet_quad(k,key,q);
    else if(q->alpha[0]|q->alpha[1]|q->alpha[2]|q->alpha[3]){
        if(event_count==DOTR_HOMING_QUADS){CHECK(0);return;}
        struct event *e=visible+event_count++;
        e->key=key>4094?4094:key; e->group=inside?group_number:0;
        for(unsigned i=0;i<4;i++)e->xy[i]=(unsigned)q->point[i].x | ((unsigned)q->point[i].y<<16);
    }
    materials|=1u<<k;count++;total++;fold(k);fold(key);
    if(k==DOTR_HOMING_RADIAL13 && q->v1>=128) beyond_sheet13++;
    fold(q->u0);fold(q->u1);fold(q->v0);fold(q->v1);fold(q->r);fold(q->g);fold(q->b);
    for(int i=0;i<4;++i){fold(q->alpha[i]);fold(q->point[i].x);fold(q->point[i].y);fold(q->point[i].depth);}
}
int ExSetAnchor(void){dotr_practice_homing_trail_group(1);return 2;}
void ExSortAnchor(int s,int ot,int z){CHECK(s==2 && ot==1 && z==0);dotr_practice_homing_trail_group(0);}
void *ExGetMyOT(void){return (void*)1;}
void ExAssignTexture(void *p,void *t,int mode){(void)p;(void)mode;tex=(unsigned)t;}
void ExAssignAlpha(void *p,uint64_t a){(void)p;blend=(unsigned)a;}
void ExAssignClamp(void *p,uint64_t c){(void)p;(void)c;}
static unsigned word(const unsigned char *p){unsigned x;memcpy(&x,p,4);return x;}
void ExSortPrim(void *raw,int ot,int key){
    const unsigned char *p=raw;
    unsigned tag=p[0],k;
    dotr_homing_quad_t q={0};
    if(tag==8){CHECK(inside && ot==0 && blend==0x48);k=DOTR_HOMING_TRAIL;key=0;}
    else if(tag==9){CHECK(ot==1 && blend==0x88 && tex==15);k=DOTR_HOMING_NUMBER15;}
    else {CHECK(tag==12 && ot==1);
        k=tex==0?DOTR_HOMING_BURST0:tex==7?DOTR_HOMING_HIT7:tex==1?DOTR_HOMING_RADIAL1:
            tex==13?DOTR_HOMING_RADIAL13:blend==0x42?DOTR_HOMING_FLAME15_SUB:DOTR_HOMING_FLAME15_ADD;
        CHECK(blend==(tex==7?0x88:k==DOTR_HOMING_FLAME15_SUB?0x42:0x48));}
    for(unsigned i=0;i<4;i++){
        const unsigned char *col=p+16+(tag==9?0:i*(tag==8?16:24));
        const unsigned char *v=tag==9?p+24+i*16:col;
        const unsigned char *xyz=v+(tag==12?16:8);
        q.r=col[0];q.g=col[1];q.b=col[2];q.alpha[i]=col[3];
        unsigned xy=word(xyz);
        q.point[i].x=xy;q.point[i].y=xy>>16;q.point[i].depth=word(xyz+4)&0xffffff;
        if(tag!=8){unsigned uv=word(v+(tag==9?0:8));int u=(uv&0x3fff)>>4,vv=((uv>>16)&0x3fff)>>4;
            if(i==0){q.u0=u;q.v0=vv;}if(i==3){q.u1=u;q.v1=vv;}}
    }
    dotr_practice_homing_quad(k,key,&q);
}
int LkInitTex2(int*out,int id){out[0]=id;return 0;}
void func_00195108(void*p,int n){memset(p,0,n);}
int func_0019A5C8(void){rng=rng*1664525u+1013904223u;return rng>>8;}
int func_001A23B0(float x){return (int)x;}
float func_001A6C60(float x){return __builtin_sqrtf(x);}
float RhMath_Cos(float a){return cosf(a);}
float RhMath_Sin(float a){return sinf(a);}
void RhView_GetWorldScreenMatrix(void *m){(void)m;CHECK(0);}
float SzView_GetScreenDistance(int x){(void)x;return 800;}
int SzEffect_GetTarget(void){return 4;}
int SzEffect_GetFrom(void){return 2;}
void SzEffect_GetPos(int k,float*p){(void)k;p[0]=p[1]=p[2]=0;}
int SzEffect_GetPos2(int k,int unit,float*p){(void)k;p[0]=unit*10;p[1]=3;p[2]=5;return 1;}
void SzDuel_CalcUnitPos(int x,int z,int h,float*p){p[0]=x;p[1]=h;p[2]=z;}
static void view(void *p){float *m=(float*)((char*)p+0x30);memset(m,0,64);
    m[0]=128;m[5]=128;m[10]=32;m[12]=((scene&1)?2048:4)*256;m[13]=2048*256;m[14]=512*256;m[15]=256;}
int LkRotSF(void*p){view(p);return 0;}
void LkSetCoordinate(void*p){view(p);}
int LkSetAngleW2S(void*p,int a,int b){(void)p;(void)a;(void)b;return tick*384;}
void LkVec2Rot(float*p,int*a){(void)p;a[0]=a[1]=a[2]=0;}
void RhGeom_GetRotVectorMatrix(float*m,float*v,int a){(void)m;(void)v;(void)a;}
void RhGeom_MulMatrixVector(float*d,float*m,float*v){(void)m;memcpy(d,v,16);}
int LkMoveHoming(float*p,float*t,float*v,int limit){(void)t;(void)limit;for(int j=0;j<3;j++)p[j]+=v[j]*0.5f;return 0;}
float RhGeom_GetPointsDistance(float*a,float*b){(void)a;(void)b;return tick<19?100:0;}

__attribute__((noinline)) void homing_done(void){__asm__ volatile("");}
int main(void){
    tag_materials();
    for(unsigned member=0;member<2;++member)for(scene=0;scene<6;++scene){
        for(unsigned variant=0;variant<2;++variant){
            int (*play)(void*,int)=member?(variant?native_c547:original_c547):(variant?native_c509:original_c509);
            rng=3+scene;inside=0;
            for(tick=0;tick<190;++tick){
                int arg=tick?-1:(scene/2==2?0x10000:0)+(scene/2==1?1234:0);
                hash=123;count=0;
                presenting=variant;group_number=event_count=0;
                if(presenting){span.bytes=0;CHECK(!dotr_homing_begin(&capture,&span,&mats,1536.f,1792.f));}
                int result=play(work,arg);
                if(presenting){
                    int status=dotr_homing_finish(&capture,0);
                    if(status){frame_errors++;} CHECK(!status);
                    if(span.bytes>peak_bytes)peak_bytes=span.bytes;
                    if(!status){CHECK(packet_order()==ref_packets[tick]);readback++;}
                } else ref_packets[tick]=expected_order();
                struct record now={hash,count,rng,statehash(),result};
                if(!variant)ref[tick]=now;
                else {CHECK(hash==ref[tick].hash);CHECK(count==ref[tick].count);CHECK(rng==ref[tick].rng);
                      CHECK(now.workhash==ref[tick].workhash);CHECK(result==ref[tick].result);ticks++;}
                CHECK(!inside);
                if(result==8)break;
            }
        }
        cases++;
    }
    /* An accepted raw hit can still exceed capacity during packet expansion.
     * Do not publish any part of that frame or retain the active owner. */
    dotr_homing_quad_t hit={.u1=64,.v1=64,.r=128,.g=128,.b=128};
    for(int i=0;i<4;i++){hit.alpha[i]=128;hit.point[i].w=1;}
    span.bytes=32;span.capacity=32+4*sizeof(pvr_vertex_t);
    CHECK(!dotr_homing_begin(&capture,&span,&mats,0,0));
    packet_quad(DOTR_HOMING_HIT7,0,&hit);
    CHECK(dotr_homing_finish(&capture,0)==-ENOSPC && span.bytes==32);
    CHECK(!dotr_homing_begin(&capture,&span,&mats,0,0));
    packet_group(1);
    CHECK(dotr_homing_finish(&capture,-EIO)==-EIO && span.bytes==32);
    homing_done();return 0;
}
