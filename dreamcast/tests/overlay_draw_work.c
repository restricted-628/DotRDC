/* Exercise the original C603 producer and the shared closed-ring cache.
 * A deterministic projector supplies clipped/accepted endpoints only. */
#include "mod/c603.c"
#include "dreamcast/effect_ring_edges.h"
#include "dreamcast/projected_xyz.h"

static unsigned checks, errors, projections, seed, grid_mode, cards, erase, emitted;
#define CHECK(e) do { ++checks; if (!(e)) ++errors; } while(0)

s32 func_00205440(void *point, void *view, void *xyz, f32 *w) {
    (void)view;
    ++projections;
    const unsigned id=(unsigned)*(float *)point;
    if (!grid_mode && ((id*17u+seed)%7 < seed%8))
        return 0;
    dotr_store_projected_xyz(xyz, 200+id, 300+id, 0x320000+id);
    *w=100.5f+id;
    return 1;
}
s32 func_001A23B0(f32 arg) { return (s32)arg; }
s32 func_001D9F00(void *card, s32 flag) { (void)card; return flag==1; }
void dotr_practice_c603_card(const void *source, const void *node, unsigned mode) {
    CHECK(source!=NULL && node!=NULL && mode==erase);
    ++cards;
}
void dotr_practice_c603_quad(const dotr_c603_quad_t *q) {
    CHECK(q!=NULL);
    if (!q) return;
    unsigned id=q->v/16*16+q->u/16;
    CHECK(q->gain==(id%3 ? 0 : 128) && (erase || q->gain));
    for (unsigned j=0;j<4;++j) CHECK(q->x[j]==200+id && q->view_w[j]==100.5f+id);
    ++emitted;
}

static void compare_ring(void) {
    float points[60];
    for(unsigned k=0;k<60;++k) points[k]=k;
    for(seed=0;seed<64;++seed) {
        dotr_ring_edges_t cache;
        unsigned char a[96], b[96];
        float da[4]={-1,-2,-3,-4}, db[4]={-1,-2,-3,-4};
        __builtin_memset(a,0xa5,sizeof(a));
        __builtin_memcpy(b,a,sizeof(a));
        unsigned one=0,two=0;
        for(int i=0;i<30;++i) {
            unsigned next=(i+1)%30;
            unsigned index[]={2*i,2*i+1,2*next,2*next+1};
            unsigned expected=0;
            projections=0;
            for(unsigned k=0;k<4;++k)
                expected |= func_00205440(points+index[k],0,a+24*k,da+k) << (20+k);
            one+=projections; projections=0;
            unsigned got=dotr_ring_project_section(&cache,i,NULL,points,points+1,
                          points+2*next,points+2*next+1,b,24,db);
            two+=projections;
            CHECK(got==expected && !__builtin_memcmp(a,b,sizeof(a)) &&
                  !__builtin_memcmp(da,db,sizeof(da)));
            /* Preserve later packet edits: reuse projected geometry, never
             * copy a preceding segment's emitted/forced sort depth. */
            a[5]=b[5]=(unsigned char)(i+1);
            a[7]=b[7]=(unsigned char)(2*i+3);
        }
        CHECK(one==120 && two==60);
    }
}

static Grid_c602_01E01620 grid;
__attribute__((noinline)) void dotr_draw_work_result(void) { __asm__ volatile(""); }
int main(void) {
    compare_ring();
    grid_mode=1;
    Obj_c602_01E01620 o={.f90=8};
    Cam_c602_01E01620 cam={0};
    grid.tw=256; grid.th=368;
    for(unsigned i=0;i<23*16;++i) {
        grid.alpha[i/16][i%16]=i%3 ? 0 : 128;
        grid.pos[i/16][i%16].x=i;
    }
    for(erase=0;erase<=1;++erase) {
        grid.flags=0x40000001 | (erase << 11);
        projections=cards=emitted=0;
        func_01E00120_c603(&o,&cam,&grid);
        CHECK(cards==1 && emitted==(erase?368u:123u) && projections==4*emitted);
        CHECK(grid.u==240 && grid.v==352 && grid.col.a==0);
    }
    dotr_draw_work_result(); return errors!=0;
}
