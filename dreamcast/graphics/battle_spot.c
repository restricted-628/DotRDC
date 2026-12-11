#include "battle_spot.h"
#include "practice_effect_order.h"
#include "dreamcast/geom_transform.h"
#include <math.h>

extern float RhMath_Cos(float), RhMath_Sin(float);
static dotr_battle_order_t *active;
enum { END = UINT16_MAX, SECTORS = 36 };

void dotr_b540_bind_spot(dotr_b540_material_t *material) {
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.shading = PVR_SHADE_GOURAUD;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    /* Premultiply the radial gain into RGB; the original starts at
     * 255/128 strength, which would be lost by clamping source alpha. */
    c.blend.src = PVR_BLEND_ONE;
    c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&material->additive, &c);
    const float step=6.2831855f/SECTORS;
    for(unsigned i=0;i<SECTORS;++i) {
        material->rim[i][0]=RhMath_Cos(step*i);
        material->rim[i][1]=RhMath_Sin(step*i);
    }
}

static bool overlaps(const void *a, size_t na, const void *b, size_t nb) {
    uintptr_t x=(uintptr_t)a, y=(uintptr_t)b;
    return x<=y ? y-x<na : x-y<nb;
}

int dotr_battle_order_begin(dotr_battle_order_t *s, dotr_field_packet_buffer_t *out,
                            dotr_battle_run_t *runs, unsigned limit,
                            const dotr_b540_material_t *material, float x, float y) {
    if(active) return -EBUSY;
    if(!s || !out || !out->packets || !runs || !limit || limit>END || !material ||
       out->bytes>out->capacity || (((uintptr_t)out->packets|out->bytes)&31) ||
       !isfinite(x) || !isfinite(y)) return -EINVAL;
    if(overlaps(out->packets,out->capacity,s,sizeof(*s)) ||
       overlaps(out->packets,out->capacity,runs,limit*sizeof(*runs)) ||
       overlaps(out->packets,out->capacity,material,sizeof(*material))) return -EINVAL;
    *s=(dotr_battle_order_t){.out=out,.base=out->packets,.capacity=out->capacity,
                              .start=out->bytes,.runs=runs,.limit=limit,
                              .head=END,.material=material,.x=x,.y=y};
    active=s;
    return 0;
}

static int enqueue(dotr_battle_order_t *s, uint32_t key, const void *packets, size_t bytes) {
    if(s->used==s->limit || bytes>s->capacity-s->start-s->total)
        return s->error=-ENOSPC;
    unsigned at=s->head, prev=END, n=s->used++;
    key=dotr_effect_ot_key(key);
    /* Later draws precede earlier ones at the same key. */
    while(at!=END && s->runs[at].key>key) { prev=at; at=s->runs[at].next; }
    s->runs[n]=(dotr_battle_run_t){.key=key,.next=at,.packets=packets,.bytes=bytes};
    if(prev==END) s->head=n; else s->runs[prev].next=n;
    s->total+=bytes;
    return 0;
}

int dotr_battle_order_ready(dotr_battle_order_t *s, uint32_t key, const void *packets, size_t bytes) {
    if(!s || s!=active) return -ESTALE;
    if(s->error) return s->error;
    if(!packets || !bytes || (((uintptr_t)packets|bytes)&31) ||
       overlaps(packets,bytes,s->base,s->capacity)) return s->error=-EINVAL;
    return enqueue(s,key,packets,bytes);
}

static bool project(float p[4], dotr_spot_xy_t *xy) {
    float q=1.0f/p[3], x=p[0]*q, y=p[1]*q, z=p[2]*q;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return false;
    *xy=(dotr_spot_xy_t){(uint16_t)(x*16),(uint16_t)(y*16)};
    return true;
}

/* Count and emit use the identical walk. A clipped sector breaks the
 * pair: never bridge a missing wedge. No strip crosses this run. */
static unsigned walk(const dotr_battle_order_t *s, pvr_vertex_t *dst) {
    unsigned used=0;
    for(int i=SECTORS-1;i>=0;--i) {
        if(!(s->visible & (UINT64_C(1)<<i))) continue;
        bool pair=i>0 && (s->visible & (UINT64_C(1)<<(i-1)));
        unsigned n=pair?4:3;
        if(dst) {
            const dotr_spot_xy_t *p[]={&s->rim[i+1],&s->center,&s->rim[i],&s->rim[pair?i-1:i]};
            for(unsigned j=0;j<n;++j)
                *dst++=(pvr_vertex_t){.flags=j+1==n?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX,
                    .x=(float)p[j]->x*0x1p-4f-s->x,.y=(float)p[j]->y*0x1p-4f-s->y,
                    .z=0xffffff*0x1p-24f,.argb=j==1?s->color:0xff000000u};
        }
        used+=n;
        if(pair) --i;
    }
    return used;
}

int dotr_b540_record_spot(uint32_t flags, int count, int height, float radius,
                          unsigned r, unsigned g, unsigned b, unsigned gain,
                          const float matrix[16]) {
    dotr_battle_order_t *s=active;
    if(!s) return -ESTALE;
    if(s->error) return s->error;
    if(s->recorded) return s->error=-EALREADY;
    if(!matrix || !isfinite(radius)) return s->error=-EINVAL;
    /* Only B540's authenticated additive, forced-front, single draw.
     * Other spot copies can subtract, sort per triangle or draw twice. */
    if(flags!=0x80000 || count!=SECTORS || r>128 || g>128 || b>128 || gain>255)
        return s->error=-ENOTSUP;
    s->recorded=true;
    float z=height*0.1f;
    float center[4]={0,0,z,1};
    dotr_geom_transform_batch(center,matrix,center,1);
    if(!project(center,&s->center)) return 0;
    bool previous=false;
    for(unsigned first=0;first<=SECTORS;first+=8) {
        float p[8][4];
        unsigned n=SECTORS+1-first;
        if(n>8) n=8;
        for(unsigned j=0;j<n;++j) {
            unsigned i=first+j;
            p[j][0]=i==SECTORS?radius:radius*s->material->rim[i][0];
            p[j][1]=i==SECTORS?0:radius*s->material->rim[i][1];
            p[j][2]=z; p[j][3]=1;
        }
        dotr_geom_transform_batch(p,matrix,p,n);
        for(unsigned j=0;j<n;++j) {
            unsigned i=first+j;
            bool valid=project(p[j],&s->rim[i]);
            if(valid && previous) s->visible|=UINT64_C(1)<<(i-1);
            previous=valid;
        }
    }
    unsigned n=walk(s,NULL);
    s->color=0xff000000u|(((r*gain+64)>>7)<<16)|(((g*gain+64)>>7)<<8)|((b*gain+64)>>7);
    return n?enqueue(s,0,NULL,sizeof(pvr_poly_hdr_t)+n*sizeof(pvr_vertex_t)):0;
}

int dotr_battle_order_finish(dotr_battle_order_t *s, int invoke_status) {
    if(!s || s!=active) return -ESTALE;
    active=NULL;
    if(invoke_status<0 || s->error) return invoke_status<0?invoke_status:s->error;
    if(s->out->bytes!=s->start || s->out->packets!=s->base ||
       s->out->capacity!=s->capacity) return -ESTALE;
    uint8_t *dst=(uint8_t *)s->out->packets+s->start;
    for(unsigned at=s->head;at!=END;at=s->runs[at].next) {
        const dotr_battle_run_t *run=&s->runs[at];
        if(run->packets) memcpy(dst,run->packets,run->bytes);
        else {
            memcpy(dst,&s->material->additive,sizeof(pvr_poly_hdr_t));
            walk(s,(pvr_vertex_t *)(dst+sizeof(pvr_poly_hdr_t)));
        }
        dst+=run->bytes;
    }
    s->out->bytes+=s->total;
    return 0;
}
