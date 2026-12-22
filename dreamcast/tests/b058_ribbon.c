/* Exercise the actual ribbon builder. Record its output before projection. */
#include "mod/b058.c"
static Game_b058_01E023F0 scene;
static Obj_b058_01E023F0 drop;
static u8 packet[0x90], list, texture;
static void *rect, *matrix;
static unsigned step, edge;
static volatile unsigned quads, failures;
static void event(unsigned n) { failures += step++ != n; }
u8 *ExGetMyOT(void) { event(0); return &list; }
void RH2_DATA_IN2(void *dst, s16 kind, s16 index) {
    event(1); rect=dst; failures += kind!=0x96 || index!=drop.page;
}
s32 PAINT__GT4_SET_IN(void *p) { event(2); failures += p!=packet; return 0; }
s32 GT4_IN_RGBA(void *p, const void *rgba, s32 which) {
    event(3); failures += p!=packet || rgba!=drop.col || which; return 0;
}
void POLPAN_UVIN_(void *p, void *r, s32 frame) {
    event(4); failures += p!=packet || r!=rect || frame;
}
s32 ExAssignTexture(void *p, void *tex, s32 mode) {
    event(5); failures += p!=packet || tex!=&texture || mode!=1; return 0;
}
void S_I_P_IN(void *out, void *scale, void *rot, void *pos) {
    const Vec4f *v=pos; event(1); matrix=out;
    failures += scale!=NULL || rot!=&drop.rot || v->x!=-3 || v->y!=7 || v->z!=12;
}
s32 PAINT_PIRM_G4(void *corners, void *p, void *m, void *ot) {
    Vec4f *v=corners; event(2+edge);
    failures += p!=packet || m!=matrix || ot!=&list || edge>=7;
    for (unsigned i=0;i<4;++i) {
        unsigned point=edge+(i<2), half=10-point;
        float z=scene.rows[drop.row][point].z;
        failures += v[i].x!=scene.rows[drop.row][point].x || v[i].y!=0 ||
                    v[i].z!=((i&1) ? z+half : z-half);
    }
    ++edge; ++quads; return 1;
}
__attribute__((noinline)) int dotr_b058_result(void) { return failures!=0; }
int main(void) {
    scene.tex=&texture; drop.x=-3; drop.y=7; drop.z=12;
    for (unsigned r=0;r<7;++r) for (unsigned i=0;i<8;++i)
        scene.rows[r][i]=(Vec4f){100*r+3*i,0,40*r+5*i,1};
    for(drop.row=0;drop.row<7;++drop.row) {
        drop.page=drop.row+3; step=edge=0;
        func_01E023F0_b058(&scene,&drop,packet,0);
        failures += step!=6 || edge;
        step=0;
        func_01E023F0_b058(&scene,&drop,packet,1);
        failures += step!=9 || edge!=7;
    }
    return dotr_b058_result();
}
