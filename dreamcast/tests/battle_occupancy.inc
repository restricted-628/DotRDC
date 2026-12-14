/* Count full-visibility placements using the production stage traversal,
 * Compact bindings and resident Sea placement table. Control the camera,
 * clock and visibility: include the storm bolt and both shadow casters.
 * This is a packet stress case, not a measured game frame. */
typedef uint8_t u8;
typedef int s32;
typedef struct { uint8_t pad[0x46], modelId; } Unit;
static Unit units[2] = {{.modelId=20},{.modelId=21}};
static int battleStateWords[2]={0,256};
static Unit *SzDuel_GetUnit(int side,int index) { return &units[side]; }
static void advance_stage(void) {}
static int SzModel_GetDrawFlag(int slot) { return 1; }
static int SzModel_IsModelDisp(int slot) {
    return slot>=20 || view.slots[slot-7]!=NULL;
}
static void SzModel_GetPos(int slot,float *p) { memset(p,0,16); }
static void SzModel_GetRot(int slot,int *r) { memset(r,0,16); }
static float SzModel_GetAnimFrame(int slot) { return 0; }
static int SzModel_GetAnimFrameMax(int slot,int clip) { return 1; }
static int SzModel_SetAnimFrame(int slot,float frame) { return 1; }
#include "../../src/battle/native_stage.inc"

enum { PLACEMENTS, OP, PT, ORDERED, TEXTURES, NUM_FIELDS };
static volatile unsigned occupancy[10][NUM_FIELDS];
/* Feed the real indexed strips through both extremes of the display
 * policy. The projection here isn't a camera or a performance sample. */
static void check_arena_policy(const dotr_practice_model_draw_t *m) {
    static dotr_model_vertex_t vertices[DOTR_WORLD_VERTICES];
    static bool visible[DOTR_WORLD_VERTICES];
    static _Alignas(32) unsigned char list[1024*1024];
    size_t count=m->mesh.projected_count;
    unsigned op=32u*m->opaque_packets,pt=32u*m->cutout_packets,tr=32u*m->blend_packets;
    CHECK(m->sheet_phase && m->sheet_phase->trim_display);
    CHECK(count<=DOTR_WORLD_VERTICES && op+pt+tr<=sizeof list);
    if(!m->sheet_phase || count>DOTR_WORLD_VERTICES || op+pt+tr>sizeof list) return;
    for(int hidden=0;hidden<=1;++hidden) {
        for(size_t i=0;i<count;++i) {
            visible[i]=true;
            vertices[i].screen[0]=hidden ? 641 : 320;
        }
        dotr_field_packet_buffer_t a={list,op,0},b={list+op,pt,0},c={list+op+pt,tr,0};
        CHECK(!dotr_retained_field_emit_mixed(&m->mesh,vertices,visible,m->materials,16,
                                               m->sheet_phase,&a,&b,&c));
        CHECK(hidden ? !(a.bytes|b.bytes|c.bytes) :
                       a.bytes==op && b.bytes==pt && c.bytes==tr);
    }
}

static int count_placement(void *context,const dotr_stage_draw_t *d) {
    volatile unsigned *row=occupancy[stage];
    if(d->kind==DOTR_STAGE_SHADOW) {
        /* One header and seven unclipped receiver bands per caster. */
        row[ORDERED]+=32*(1+7*6);
    } else if(d->kind==DOTR_STAGE_MIRROR) {
        row[ORDERED]+=sea_waves;
    } else {
        const dotr_practice_model_draw_t *m=view.slots[d->slot-7];
        if(!m) return -ENOENT;
        ++row[PLACEMENTS];
        row[OP]+=32u*m->opaque_packets;
        row[PT]+=32u*m->cutout_packets;
        row[ORDERED]+=32u*m->blend_packets;
    }
    return 0;
}
