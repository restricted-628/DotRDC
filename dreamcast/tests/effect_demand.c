/* Exercise real SzEffect load/clear with delayed owned-range callbacks. */
#define DOTR_DCO_STOCK_PILOT
#define DOTR_DCO_SHARED_WINDOW
#define DOTR_SECTL_AFS
#include "../../src/battle/szeffect.c"

volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)
static unsigned issued, freed, published;
static int cached;
static Input_001F3E40 q[8];
static dotr_file_owned_complete_t callbacks[8];
const char dotr_sectl_path[]="SOUND/CARD/SECTL.AFS";
const unsigned dotr_sectl_file_bytes=2056192;
void SzMem_Free(s32 p) { CHECK(p!=0); ++freed; }
int dotr_pilot_close(unsigned i,int completion) { return 0; }
int dotr_pilot_has_member(unsigned kind,unsigned card) { return 1; }
int dotr_shared_effect_can_start(unsigned kind,unsigned card) { return cached ? 0 : -EAGAIN; }
int dotr_shared_effect_range(unsigned kind,unsigned card,dotr_effect_range_t *r) {
    *r=(dotr_effect_range_t){"DATA/test",16384,4096,6144};
    return 0;
}
int dotr_shared_effect_publish(unsigned kind,unsigned card,const void *p,unsigned off,unsigned n) {
    CHECK(off==4096 && n==6144 && p);
    ++published;
    cached=1;
    return 0;
}
int dotr_sectl_member(unsigned card,unsigned *pos,unsigned *bytes) {
    *pos=8192+card*2048;
    *bytes=2048;
    return 1;
}
int dotr_sectl_verify(unsigned card,const void *p,unsigned off,unsigned n) {
    return card==500 && p && off==8192+500*2048 && n==2048;
}
void *dotr_file_queue_named_range(const char *path,unsigned size,unsigned off,unsigned n,
                                  int owner,dotr_file_owned_complete_t cb,int arg) {
    CHECK(owner==(path==dotr_sectl_path ? 0xc00 : 0x800));
    Input_001F3E40 *input=q+issued;
    callbacks[issued++]=cb;
    *input=(Input_001F3E40){.offset=off,.length=n,.value=(s32)input,.index=arg};
    return input;
}
static __attribute__((noipa,noreturn)) void demand_done(void) { for(;;) {} }
int main(void) {
    Entry_001F3910 *a=(void *)SzEffect_LoadModule(0,500,0,NULL);
    CHECK(a && a->state==1 && issued==1);
    SzEffect_Clear();
    Entry_001F3910 *b=(void *)SzEffect_LoadModule(0,500,0,NULL);
    CHECK(b && a!=b && issued==2);
    callbacks[0](q,1);
    CHECK(!published && freed==1 && issued==2);
    callbacks[1](q+1,1);
    CHECK(published==1 && freed==2 && issued==3 && b->state==1);
    callbacks[2](q+2,1);
    CHECK(b->state==3 && b->resource==(s32)(q+2));
    cached=0;
    CHECK(SzEffect_LoadModule(0,500,0,NULL)==(s32)b && issued==4);
    callbacks[3](q+3,1);
    CHECK(b->state==2 && issued==4 && freed==3);
    SzEffect_Clear();
    CHECK(freed==4);
    cached=0;
    a=(void *)SzEffect_LoadModule(1,100,0,NULL);
    callbacks[4](q+4,1);
    CHECK(a && a->state==2 && issued==5 && freed==5);
    cached=0;
    b=(void *)SzEffect_LoadModule(2,0,0,NULL);
    callbacks[5](q+5,0);
    CHECK(b && !b->state && issued==6 && freed==5);
    demand_done();
}
