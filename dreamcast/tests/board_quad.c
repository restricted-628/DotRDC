/* Real libPVR clipping and expansion, controlled orthographic board camera. */
#define NDEBUG
#include "duel_leader_base_draw.c"
#include "practice_field_marks.c"
#include "board_contacts.h"

volatile unsigned checks, errors;
#define CHECK(c) do { ++checks; if(!(c)) ++errors; } while(0)
static _Alignas(32) pvr_vertex_t bank[512];
static dotr_duel_mark_t mark;
static dotr_model_view_t view;

int dotr_practice_projection(pvr_frustum_t *out, const matrix_t *world, float fx, float fy,
                             float cx, float cy, float l, float t, float r, float b, float near_z, float far_z) {
    (void)world; (void)fx; (void)fy; (void)cx; (void)cy; (void)l; (void)t;
    (void)r; (void)b; (void)near_z; (void)far_z;
    static const matrix_t matrix={{1,0,0,0},{0,0,0,0},{0,1,0,0},{0,0,0,1}};
    return pvr_frustum_init(out,&matrix,0,16,640,464,0.25f,2);
}

int dotr_duel_capture_field_marks(dotr_duel_mark_t *out, size_t capacity) {
    CHECK(capacity >= 2);
    out[0]=out[1]=mark;
    return 2;
}

static void leader(unsigned side) {
    dotr_duel_leader_material_t material={0};
    dotr_duel_leader_layer_t layer={.count=1};
    dotr_duel_leader_base_t *base=layer.bases;
    *base=(dotr_duel_leader_base_t){
        .corners={{16,0,64},{16,0,32},{-16,0,32},{-16,0,64}},
        .side=side,.opacity=128,.intensity=128,
    };
    size_t n=32;
    CHECK(!dotr_duel_leader_append(&material,&layer,&view,bank,sizeof(bank),&n));
    CHECK(n==11*32);
    unsigned clipped=0;
    for(unsigned i=2;i<n/32;i++) {
        const pvr_vertex_t *v=bank+i;
        if(v->x==0) ++clipped;
        CHECK(v->u==side*0.5f+(16-v->x)/64 && v->v==(64-v->y)/32);
    }
    CHECK(clipped>0);
    base->outline=true;
    const size_t fill=n;
    n=32;
    CHECK(!dotr_duel_leader_append(&material,&layer,&view,bank,sizeof(bank),&n));
    CHECK(n==fill+32*(1+3*PVR_GEOMETRY_LINE_VERTICES));
    const size_t exact=n;
    n=32;
    CHECK(!dotr_duel_leader_append(&material,&layer,&view,bank,exact,&n) && n==exact);
    n=32;
    CHECK(dotr_duel_leader_append(&material,&layer,&view,bank,exact-32,&n)==-ENOSPC && n==32);
    for(unsigned i=0;i<4;i++) base->corners[i][0]-=64;
    CHECK(!dotr_duel_leader_append(&material,&layer,&view,bank,32,&n) && n==32);
}

__attribute__((noinline)) void board_quad_done(void) { __asm__ volatile(""); }
int main(void) {
    leader(0);
    leader(1);
    dotr_practice_mark_materials_t materials={0};
    for(unsigned kind=0; kind<2; ++kind) {
        mark=(dotr_duel_mark_t){.position={120,0,80},.rgba={76,82,98,64},.kind=kind,.alpha_mode=2};
        const unsigned vertices=kind==DOTR_DUEL_MARK_HIGHLIGHT ? 4 : 12*PVR_GEOMETRY_LINE_VERTICES;
        size_t n=32;
        CHECK(!dotr_practice_append_field_marks(&materials,&view,bank,sizeof(bank),&n));
        /* Two invert/add/invert runs share their adjoining invert header. */
        CHECK(n==32*(1+5+6*vertices));
        if(kind == DOTR_DUEL_MARK_HIGHLIGHT) {
            static const float x[] = {144,144,96,96};
            static const float y[] = {56,104,56,104};
            for(unsigned i=0;i<4;i++) {
                CHECK(bank[2+i].x==x[i] && bank[2+i].y==y[i] && bank[2+i].z==1);
                CHECK(bank[2+i].flags==(i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
            }
        }
        CHECK(bank[2].argb==0xffffffff && bank[3+vertices].argb==0xff262931);
        CHECK(!memcmp(bank+2,bank+4+2*vertices,vertices*32));
        const size_t exact=n;
        n=32;
        CHECK(dotr_practice_append_field_marks(&materials,&view,bank,exact-32,&n)==-ENOSPC && n==32);
        CHECK(!dotr_practice_append_field_marks(&materials,&view,bank,exact,&n) && n==exact);
    }
    pvr_frustum_t frustum;
    CHECK(!dotr_practice_projection(&frustum,NULL,0,0,0,0,0,0,0,0,0,0));
    const pvr_mod_hdr_t header={.cmd=0x12345678};
    float centers[12][3];
    for(unsigned i=0;i<12;i++) {
        centers[i][0]=50+40*i;
        centers[i][1]=i&1 ? 35 : 0;
        centers[i][2]=120;
    }
    size_t bytes=0;
    CHECK(!dotr_board_contacts(bank,sizeof(bank),&bytes,&frustum,centers,12,&header));
    CHECK(bytes==12*192);
    for(size_t i=0;i<bytes;i+=96) {
        uint8_t *p=(uint8_t *)bank+i;
        CHECK(!memcmp(p,&header,32));
        const pvr_modifier_vol_t *tri=(const void *)(p+32);
        CHECK(tri->flags==PVR_CMD_VERTEX_EOL && tri->az==1 && tri->bz==1 && tri->cz==1);
    }
    CHECK(dotr_board_contacts(bank,bytes-32,&bytes,&frustum,centers,12,&header)==-ENOSPC && !bytes);
    centers[0][0]=4;
    CHECK(!dotr_board_contacts(bank,sizeof(bank),&bytes,&frustum,centers,1,&header));
    CHECK(bytes==288);
    centers[0][0]=-100;
    CHECK(!dotr_board_contacts(bank,sizeof(bank),&bytes,&frustum,centers,1,&header) && !bytes);
    board_quad_done();
    return 0;
}
