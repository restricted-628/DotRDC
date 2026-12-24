/* Replay the whole C523 against its original packet producer. Device, view,
 * model position and submission endpoints are controlled; real particle clock,
 * UV stepping, RNG schedule, packet sorting and PVR header compiler execute. */
#include "practice_c557.h"
#include "practice_c603.h"
#include <errno.h>
#include <string.h>

extern int reference523(void *,int),native523(void *,int);
static _Alignas(32) unsigned char raw[0x470],port[0x470],packets[16384];
static dotr_practice_c557_materials_t mat;
static dotr_practice_c557_t capture;
static unsigned reads,rng,seen[3],attempts;
static volatile unsigned checks,errors,first_error,tested;
static unsigned alpha,nu,nv;
static float w[4];
#define CHECK(v) do { ++checks; if(!(v)) { if(!errors) first_error=__LINE__; ++errors; } } while(0)
struct draw {unsigned k,cell,order,rgba; uint16_t x[4],y[4]; float w[4];};
static struct draw draws[34];
static unsigned count;
int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
int func_0019A5C8(void) { rng=rng*1664525u+1013904223u; return rng>>1; }
void func_00195108(void *p,int n) { CHECK(n==0x470); memset(p,0,n); }
int SzText_LoadRequest(int set,int id) { const int ids[]={1,15,0}; CHECK(set==4 && reads<3 && ids[reads]==id); reads++; return 0; }
int SzEffect_GetPos(int target,void *pos) { (void)pos; CHECK(!target); return 1; }
void *ExGetMyOT(void) { return (void *)39; }
int dotr_f2u_sat(float v) { return (int)v; }
int dotr_f2i_sat(float v) { return (int)v; }
float RhMath_Cos(float x) { (void)x; ++errors;return 0; }
float RhMath_Sin(float x) { (void)x; ++errors;return 0; }
void Ex3d_GetLookVector(int *v) { memset(v,0,16); }
void RhView_GetWorldScreenMatrix(void *m) { memset(m,0,64); }
void RhGeom_GetScaleRotXYZTransMatrix(void *m,void *s,void *r,void *p) {(void)s;(void)r;(void)p;memset(m,0,64);}
void RhGeom_MulMatrix(void *m,void *n) { (void)m;(void)n; }
int Ex3d_RotTransPers(void *point,void *view,void *dst,float *depth) {
    const float *p=point; (void)view;
    uint64_t xyz=(uint16_t)(32000+(int)(p[0]*16)) | ((uint64_t)(uint16_t)(30100+(int)(p[1]*16))<<16);
    memcpy(dst,&xyz,8); w[attempts++%4]=*depth=70+p[2]; return attempts%79!=0;
}
int dotr_effect_project_xy(const void *point,const void *view,float *x,float *y,float *depth) {
    uint64_t xyz;
    if(!Ex3d_RotTransPers((void *)point,(void *)view,&xyz,depth)) return 0;
    *x=(uint16_t)xyz/16.f;
    *y=(uint16_t)(xyz>>16)/16.f;
    return 1;
}
int ExAssignAlpha(void *p,int64_t val) { (void)p;alpha=(uint32_t)val;return 0; }
int ExAssignTexture(void *p,void *tex,int mode) { (void)p;CHECK(!tex && mode==1);return 0; }
int ExAssignClamp(void *p,int64_t val) { (void)p;nu=(val>>4)&1023;nv=(val>>24)&1023;return 0; }
static unsigned gain(unsigned v) { return (v*255+64)>>7; }
void ExSortPrim(void *p,int ot,int order) {
    CHECK(count<34 && ot==39); if(count>=34) return;
    const uint8_t *b=p;
    unsigned width=(((*(const uint32_t *)(b+0x30)>>4)&1023)-nu)+1;
    const unsigned k=alpha==0x42 ? 1 : width==24 ? 0 : 2;
    CHECK(alpha==(k==1?0x42:0x48) && width==(k==0?24:k==1?16:32));
    CHECK(nu==((*(const uint32_t *)(b+0x18)>>4)&1023));
    struct draw *d=draws+count++;
    d->k=k;d->cell=k==1?nv/16:nu/width+(128/width)*(nv/32);
    CHECK(d->cell<(k==0?10:k==1?8:6));d->order=order;
    d->rgba=(gain(b[19])<<24)|(gain(b[16])<<16)|(gain(b[17])<<8)|gain(b[18]);
    memcpy(d->w,w,16);
    for(unsigned i=0;i<4;i++){memcpy(d->x+i,b+32+i*24,2);memcpy(d->y+i,b+34+i*24,2);}
}
static void examine(const dotr_field_packet_buffer_t *span) {
    unsigned previous=99; size_t pos=32; uint64_t done=0;
    for(unsigned n=0;n<count;n++){
        int at=-1;
        for(unsigned j=0;j<count;j++)
            if(!(done&(UINT64_C(1)<<j)) && (at<0 || draws[at].order<=draws[j].order)) at=j;
        done|=UINT64_C(1)<<at;
        const struct draw *d=draws+at; if(!(d->rgba>>24)) continue;
        unsigned material=d->k==1?16:(d->k==0?0:10)+d->cell;
        if(previous!=material){
            if(previous==16 || material==16){
                CHECK(pos+sizeof(mat.invert)<=span->bytes && !memcmp(packets+pos,&mat.invert,sizeof(mat.invert)));
                pos+=sizeof(mat.invert);
            }
            CHECK(pos+32<=span->bytes && !memcmp(packets+pos,material==16?&mat.flame:mat.motes+material,32));
            pos+=32;previous=material;
        }
        CHECK(pos+128<=span->bytes); if(pos+128>span->bytes)return;
        const pvr_vertex_t *v=(const void *)(packets+pos);
        for(unsigned i=0;i<4;i++){
            unsigned u=d->k==1?(d->cell==7?1:103)+(i&1?15:0):(i&1?(d->k==0?23:31):0);
            unsigned t=d->k==1?(d->cell==7?103:(1+18*d->cell))+(i&2?15:0):(i&2?31:0);
            float scale=d->k==1?1/128.f:1/32.f;
            CHECK(v[i].u==u*scale && v[i].v==t*scale && v[i].argb==d->rgba);
            CHECK(v[i].x==d->x[i]*0x1p-4f-1600 && v[i].y==d->y[i]*0x1p-4f-1760 &&
                  v[i].z==1.0f/d->w[i] && v[i].flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
        }
        pos+=128;seen[d->k]|=1u<<d->cell; ++tested;
    }
    if(previous==16){
        CHECK(pos+sizeof(mat.invert)<=span->bytes && !memcmp(packets+pos,&mat.invert,sizeof(mat.invert)));
        pos+=sizeof(mat.invert);
    }
    CHECK(pos==span->bytes);
}
/* C603 is one nested OT at key zero. Equal-depth particles inserted before
 * the anchor must be drawn after it, even when all three runs subtract. */
static _Alignas(32) uint8_t cohort[160 * 1024];
int dotr_duel_capture_card_material(const void *source, const void *node, dotr_duel_card_material_t *out) {
    CHECK(source == NULL && node == &mat);
    *out = (dotr_duel_card_material_t){.large = true};
    return 0;
}
static void mixed(unsigned at, unsigned n, size_t cap) {
    dotr_field_packet_buffer_t span={.packets=cohort,.capacity=cap,.bytes=32};
    dotr_c557_draw_t q={.gain=128,.w={1,1,1,1}};
    const size_t card=32+368*128;
    CHECK(!dotr_practice_c557_begin(&capture,&mat,&span,0,0));
    for(unsigned i=0;i<=n;++i) {
        if(i==at) {
            CHECK(!dotr_practice_c523_anchor_begin(&capture));
            CHECK(span.capacity-span.bytes>=card);
            dotr_practice_c603_t breakup;
            dotr_duel_effect_cards_t loan={0};
            CHECK(!dotr_practice_c603_begin(&breakup,&span,&loan,0,0));
            dotr_practice_c603_card(NULL,&mat,1);
            dotr_c603_quad_t cell={.view_w={1,1,1,1},.gain=128};
            for(unsigned k=0;k<368;k++) {
                cell.u=(k%16)*16; cell.v=(k/16)*16; cell.x[0]=k;
                dotr_practice_c603_quad(&cell);
            }
            CHECK(!dotr_practice_c603_finish(&breakup,0));
            CHECK(loan.fragments && loan.count==1 && loan.offset+card==span.bytes);
            CHECK(!dotr_practice_c523_anchor_end(&capture));
        }
        if(i<n) {
            q.x[0]=i; q.order=i&1;
            dotr_practice_c557_draw(DOTR_C557_FLAME_SUB,&q);
        }
    }
    unsigned after=(at+1)/2;
    size_t run=32+2*sizeof(mat.invert);
    size_t prefix=(n-after)*128+(n>after?run:0);
    size_t expected=32+prefix+card+after*128+(after?run:0);
    const int status=dotr_practice_c557_finish(&capture,0);
    if(expected>cap) { CHECK(status==-ENOSPC); return; }
    CHECK(!status && span.bytes==expected && capture.anchor_offset==32+prefix);
    if(status || span.bytes!=expected) return;
    CHECK(!memcmp(cohort+capture.anchor_offset,(uint8_t[32]){0},32));
    const pvr_vertex_t *cells=(void *)(cohort+capture.anchor_offset+32);
    for(unsigned k=0;k<368;k++) {
        unsigned orig=367-k;
        CHECK(cells[4*k].x==(float)orig && cells[4*k].u==(16*(orig%16)+0.5f)/256 &&
              cells[4*k].v==(16*(orig/16)+0.5f)/512);
    }
    size_t pos=32;
    for(unsigned side=0;side<2;++side) {
        if(side) pos+=card;
        unsigned qty=side?after:n-after;
        if(!qty) continue;
        CHECK(!memcmp(cohort+pos,&mat.invert,sizeof(mat.invert)));pos+=sizeof(mat.invert);
        CHECK(!memcmp(cohort+pos,&mat.flame,32));pos+=32;
        for(int key=1;key>=0;--key) for(unsigned j=n;j--;) {
            if((j&1)!=(unsigned)key || (unsigned)(!key && j<at)!=side) continue;
            CHECK(((pvr_vertex_t *)(cohort+pos))->x==(float)j); pos+=128;
        }
        CHECK(!memcmp(cohort+pos,&mat.invert,sizeof(mat.invert)));pos+=sizeof(mat.invert);
    }
    CHECK(pos==expected);
}

__attribute__((noinline)) void c523_result(void) { __asm__ volatile(""); }
int main(void) {
    pvr_txr_surface_t atlas={.vram=(void *)0xa4040000,.width=128,.height=128,.byte_size=32768,
        .capacity=32768,.data_size=32768,.mip_levels=1,.format=PVR_TXR_SURFACE_ARGB1555,.layout=PVR_TXR_SURFACE_TWIDDLED};
    CHECK(!dotr_practice_c523_bind(&mat,&atlas));
    for(unsigned i=0;i<16;i++)
        CHECK((mat.motes[i].mode3&0x1fffffu)==pvr_to_pvr_txr_ptr((uint8_t *)atlas.vram+2048*i));
    --atlas.capacity;CHECK(dotr_practice_c523_bind(&mat,&atlas)==-EBADMSG);
    memset(&mat.invert,0x43,sizeof(mat.invert));memset(&mat.flame,0xc3,sizeof(mat.flame));
    unsigned seed=7;
    for(unsigned t=0;t<=60;t++){
        dotr_field_packet_buffer_t span={.packets=packets,.capacity=sizeof(packets),.bytes=32};
        rng=seed;attempts=count=0;int result=reference523(raw,t?-1:523);
        unsigned end=rng,projected=attempts;
        rng=seed;attempts=0;
        CHECK(!dotr_practice_c557_begin(&capture,&mat,&span,1600,1760));
        CHECK(native523(port,t?-1:523)==result);
        CHECK(!dotr_practice_c557_finish(&capture,0));
        CHECK(result==(t==60?8:t==40?2:0) && attempts==projected && rng==end);
        CHECK(!memcmp(raw,port,sizeof(raw)));
        examine(&span);seed=end;
    }
    CHECK(reads==3 && seen[0]==1023 && seen[1]==255 && seen[2]==63);
    mixed(0,0,sizeof(cohort)); mixed(0,34,sizeof(cohort)); mixed(34,34,sizeof(cohort));
    mixed(349,748,sizeof(cohort)); mixed(17,34,32+368*128+34*128+32);
    c523_result();return errors!=0;
}
