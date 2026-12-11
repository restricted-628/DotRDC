/* Both sides call the real UV clock and explicit-matrix projectors. Capture
 * material calls and initialized vertex fields, not padding in the GS packet. */
#include <stdint.h>
#include <string.h>
typedef int64_t s64;
typedef uint64_t u64;
typedef int draw_fn(int,void *,void *,void *);
struct row { draw_fn *before,*after; unsigned emitter; };
#include "billboards.inc"

static volatile unsigned checks,errors,first,cases,draws;
#define CHECK(x) do { ++checks; if(!(x)) { if(!errors) first=__LINE__; ++errors; } } while(0)
static unsigned hash,count,rng,fixed;
static volatile unsigned mismatch[8];
static unsigned trace[2][512], cursor, phase;
static volatile unsigned difference[4];
static void fold(unsigned n) {
    if(cursor<512) trace[phase][cursor++]=n;
    else CHECK(0);
    hash=(hash^n)*16777619u;
}
int ExAssignAlpha(void *p,s64 val) { (void)p;fold((unsigned)val);return 1; }
int ExAssignClamp(void *p,s64 val) { (void)p;fold(val);fold((u64)val>>32);return 1; }
int ExAssignTexture(void *p,void *texture,int mode) { (void)p;fold((unsigned)texture);fold(mode);return 1; }
void ExSortPrim(void *raw,int ot,int key) {
    unsigned char *b=raw; fold(ot);fold(key); ++count;
    for(unsigned i=0;i<4;++i) {
        uint32_t rgba,q,uv; unsigned char *v=b+16+i*24;
        memcpy(&rgba,v,4);memcpy(&q,v+4,4);memcpy(&uv,v+8,4);
        fold(rgba);fold(q);fold(fixed ? uv & 0x3fff3fff : uv);
        if(!fixed) { memcpy(&uv,v+12,4);fold(uv); }
        for(unsigned k=0;k<7;k++) fold(v[16+k]);
    }
}
/* Same deterministic signed trig inputs on both routes; deliberately
 * nontrivial so the rectangle and radial variants cannot alias. */
float RhMath_Cos(float a) { return 0.96f-0.071f*a*a; }
float RhMath_Sin(float a) { return a*(0.92f-0.027f*a*a); }
int func_0019A5C8(void) { rng=rng*1664525+1013904223;return rng>>8; }
int func_001A23B0(float x) { return (int)x; }
void RhView_GetWorldScreenMatrix(void *m) { (void)m; CHECK(0); }

typedef union { _Alignas(16) uint8_t b[0x160]; float f[0x58]; uint32_t u[0x58]; int16_t h[0xb0]; } work_t;
struct state { work_t s,p; };
static void init(struct state *st,int emitter,unsigned n) {
    memset(st,0,sizeof(*st));
    work_t *s=&st->s,*p=&st->p;
    fixed=n&1;
    unsigned rot=n&2?emitter?(1u<<30):(1u<<31):0;
    unsigned flags=fixed|rot|((n&4)?0x80000:0)|((n&8)?32:0)|((n%4)<<10);
    unsigned rect=emitter?0x20:0;
    if(fixed) {
        int16_t cell[]={0,0,n&8?32:16,n&8?16:32,0,0,128,128};
        memcpy(s->b+rect,cell,sizeof(cell));
    } else {
        s->f[rect/4+2]=n&8?0.5f:0.25f; s->f[rect/4+3]=n&8?0.25f:0.5f;
    }
    if(!emitter) {
        s->u[0x38/4]=flags; s->f[0x30/4]=12.5f;s->u[0x34/4]=0x70406020;
        s->u[0x44/4]=(n&16)?-197:35; s->h[0x4a/2]=1;
        s->h[0x4c/2]=3; s->h[0x4e/2]=4; s->h[0x52/2]=999;
        p->u[0]=3;p->f[2]=1.375f;p->f[4]=2;p->f[5]=3;p->f[6]=2;
    } else {
        s->u[0]=3;s->u[1]=flags|4;s->u[2]=0x70406020;s->f[3]=4.25f;
        for(unsigned j=0;j<4;j++) {
            unsigned k=(0x30+16*j)/4;s->f[k]=2+j;s->f[k+1]=3-j*0.75f;s->f[k+2]=1+j;
            s->h[(k+3)*2]=j%4;s->h[(k+3)*2+1]=(int)j-2;
        }
        s->h[0x130/2]=4;s->h[0x132/2]=(n&16)?-138:27;
        s->h[0x136/2]=5;s->h[0x138/2]=-4;s->h[0x13c/2]=1;
        s->h[0x13e/2]=3;s->h[0x140/2]=4;
    }
}
static void step(const struct row *r,draw_fn *fn,struct state *st,float *cam,float *vel) {
    int ret=r->emitter ? fn(39,cam,&st->s,vel) : fn(39,&st->s,&st->p,cam);
    CHECK(!ret);
}
__attribute__((noinline)) void billboards_done(void) { __asm__ volatile(""); }
int main(void) {
    for(unsigned i=0;i<sizeof(rows)/sizeof(*rows);++i) {
        const struct row *r=rows+i;
        unsigned admitted=0;
        for(unsigned n=0;n<64;n++) {
            struct state a,b;
            float cam[28]={0}, *m=cam+12, vel[]={1.1f,1.05f,1,1};
            m[0]=1.3125f;m[1]=0.17f;m[4]=-0.61f;m[5]=1.07f;m[10]=0.875f;
            m[3]=(n&1)?0.015625f:0;m[7]=-0.001953125f;
            m[12]=(n&32)?4:120;m[13]=(n&16)?6:140;m[14]=(n%11)?5:-50;m[15]=1.25f;
            init(&a,r->emitter,n);b=a;
            unsigned seed=n+17;
            for(unsigned t=0;t<3;t++) {
                cursor=phase=0;rng=seed;hash=2166136261;count=0;step(r,r->before,&a,cam,vel);
                unsigned h=hash,c=count,end=rng,words=cursor;
                cursor=0;phase=1;rng=seed;hash=2166136261;count=0;step(r,r->after,&b,cam,vel);
                if(!errors && (h!=hash || count!=c || rng!=end)) {
                    mismatch[0]=i;mismatch[1]=n;mismatch[2]=t;mismatch[3]=h;mismatch[4]=hash;
                    mismatch[5]=c;mismatch[6]=count;mismatch[7]=r->emitter;
                    for(unsigned j=0;j<cursor;++j) if(trace[0][j]!=trace[1][j]) {
                        difference[0]=j;difference[1]=trace[0][j];difference[2]=trace[1][j];difference[3]=cursor;break;
                    }
                }
                CHECK(h==hash && count==c && rng==end);
                CHECK(cursor==words && !memcmp(trace[0],trace[1],cursor*sizeof(unsigned)));
                CHECK(!memcmp(&a,&b,sizeof(a)));
                seed=end;draws+=c;admitted+=c;++cases;
            }
        }
        CHECK(admitted>0);
    }
    billboards_done();return errors!=0;
}
