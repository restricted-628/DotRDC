#include <stdint.h>
static unsigned words[2048], count, cursor, replay, projected;
static volatile unsigned cases,errors,old_projections,new_projections;
int sword_texture;
void sword_original(int,int,int,int), sword_cached(int,int,int,int);
void sword_word(unsigned value) {
    if(cursor>=2048) ++errors;
    else if(!replay) words[cursor]=value;
    else if(cursor>=count || words[cursor]!=value) ++errors;
    ++cursor;
}
extern int sword_real_project(void *,void *,void *,float *);
int Ex3d_RotTransPers(void *p,void *m,void *x,float *w) {
    ++projected; return sword_real_project(p,m,x,w);
}
void RhView_GetWorldScreenMatrix(void *p) { (void)p; ++errors; }
__attribute__((noinline)) void sword_done(void) { __asm__ volatile(""); }
int main(void) {
    const int gains[]={255,129,64,0};
    for(int len=0;len<=5;++len) for(int fixed=0;fixed<=1;++fixed)
    for(int view=0;view<4;++view) for(int a=0;a<4;++a) {
        int n=(len+2)*4;
        cursor=projected=replay=0;
        sword_original(len,fixed,view,gains[a]); count=cursor;
        if(projected!=8u*(n-1) || count<10 || (view==0 && count<=10) ||
           (view==2 && count!=10)) ++errors;
        old_projections+=projected; replay=1; cursor=projected=0;
        sword_cached(len,fixed,view,gains[a]);
        if(projected!=3u*n || cursor!=count) ++errors;
        new_projections+=projected; ++cases;
    }
    sword_done(); return errors!=0;
}
