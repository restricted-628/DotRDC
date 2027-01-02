#include "dreamcast/c_mesh.h"
#include "battle_feedback.h"

static dotr_battle_feedback_t *bound_feedback;
int dotr_battle_feedback_bind(dotr_battle_feedback_t *f) {
    if(f && (bound_feedback || f->image.vram || f->started)) return -EBUSY;
    bound_feedback=f;
    return 0;
}
#include "dreamcast/projected_xyz.h"
#include "dreamcast/effect_cell.h"

typedef struct { uint16_t width,height,first,rgba; float du,dv; } c_view_t;
/* Power-of-two extents: exact normalization without two divides per vertex. */
#define C_VIEW(w,h,first,rgba) {w,h,first,rgba,1.f/(w),1.f/(h)}
#include "c_scene_ranges.inc"
typedef struct { uint16_t id; uint8_t slots[8]; uint16_t common; } b_recipe_t;
#include "b_mesh_ranges.inc"
#undef C_VIEW

enum { C_MATERIALS=32 };
typedef struct {
    uint8_t surface,filter,blend,valid;
    pvr_ptr_t address;
} c_sampler_t;

static struct {
    dotr_duel_effect_cards_t *cards;
    pvr_poly_hdr_t border;
    size_t strip_bytes;
    dotr_duel_card_material_t card;
    bool bound;
    uint32_t history_color;
    float history_rect[4];
    unsigned prepared,ready,progress,material_count,indexed;
    dotr_vram_read_t read;
    unsigned b_ready[(sizeof b_views/sizeof *b_views+31)/32];
    const b_recipe_t *recipe;
    pvr_txr_surface_t view[24+sizeof b_views/sizeof *b_views];
    pvr_poly_hdr_t headers[C_MATERIALS];
    c_sampler_t samplers[C_MATERIALS];
} scene;

_Static_assert(sizeof scene.view/sizeof *scene.view<=DOTR_MESH_ACTOR,"reserved bound_feedback surface");
static dotr_battle_capture_fn capture_actor;
static void *capture_context;
static dotr_battle_crop_t actor_crop;
static bool actor_recorded;

int dotr_battle_shot_bind(dotr_battle_capture_fn fn,void *context) {
    if(fn && capture_actor) return -EBUSY;
    if(!!fn!=!!context) return -EINVAL;
    capture_actor=fn;
    capture_context=context;
    actor_recorded=false;
    actor_crop=(dotr_battle_crop_t){0};
    return 0;
}

void dotr_b_mesh_shot(void *packet,int unit,unsigned filter) {
    if(pool.error) return;
    if(!pool.out || !scene.recipe || !capture_actor || !packet ||
       !dotr_b_model_recipe(DOTR_POOL_RECIPE(scene.recipe->id))) {
        pool.error=-ESTALE;
        return;
    }
    if(filter>1) {
        pool.error=-EINVAL;
        return;
    }
    actor_crop=(dotr_battle_crop_t){0};
    int rc=capture_actor(capture_context,unit,filter,&actor_crop);
    if(rc) {
        pool.error=rc<0 ? rc : -EIO;
        return;
    }
    const pvr_txr_surface_t *s=actor_crop.image;
    if(s && (!s->vram || !actor_crop.width || !actor_crop.height ||
             actor_crop.shift_x>2 || actor_crop.shift_y>2 ||
             actor_crop.width>((unsigned)s->width<<actor_crop.shift_x) ||
             actor_crop.height>((unsigned)s->height<<actor_crop.shift_y))) {
        pool.error=-ESTALE;
        return;
    }
    actor_recorded=true;
    dotr_mesh_surface(packet,DOTR_MESH_ACTOR,filter);
}

/* The callback consumes the current overlay's state and RNG synchronously.
 * Its primitives are private to this shot, not entries in the scene sorter.
 * Capture headers as well: scene material ordinals expire after finish. */
void dotr_b_mesh_post(void *(*draw)(void *)) {
    if(pool.error) return;
    if(!pool.out || !actor_recorded || !draw || !capture_actor || !scene.recipe) {
        pool.error=-ESTALE;
        return;
    }
    unsigned first=pool.count;
    draw(NULL);
    unsigned end=pool.count;
    pool.count=first;
    unsigned indexed=scene.indexed;
    if(scene.indexed>first) scene.indexed=first;
    if(pool.error || !actor_crop.image || end==first) return;
    if(!actor_crop.post || !actor_crop.post_bytes || *actor_crop.post_bytes || end<first ||
       (uintptr_t)actor_crop.post%32 || (end-first)>actor_crop.post_capacity/(sizeof(pvr_poly_hdr_t)+sizeof(orbit_quad_t))) {
        pool.error=-ENOSPC;
        return;
    }
    uint8_t *out=actor_crop.post;
    for(unsigned i=first;i<end;++i) {
        const orbit_quad_t *src=(const void *)pool.packets;
        orbit_quad_t q=src[i<indexed ? src[i].v[3].oargb : i];
        unsigned key=q.v[1].oargb;
        if(key>=scene.material_count || scene.samplers[key].surface==DOTR_MESH_ACTOR) {
            pool.error=-EINVAL;
            return;
        }
        /* The original post writers mask alpha. A depth test against
         * the opaque snapshot excludes the lower-depth clear plane. */
        pvr_poly_hdr_t header=scene.headers[key];
        header.m1.depth_cmp=PVR_DEPTHCMP_LEQUAL;
        memcpy(out,&header,sizeof header);
        out+=sizeof header;
        for(unsigned j=0;j<4;++j) {
            q.v[j].x=(q.v[j].x-actor_crop.x)/(1<<actor_crop.shift_x);
            q.v[j].y=(q.v[j].y-actor_crop.y)/(1<<actor_crop.shift_y);
            q.v[j].z=0x1p-25f;
            q.v[j].oargb=0;
        }
        memcpy(out,&q,sizeof q);
        out+=sizeof q;
    }
    *actor_crop.post_bytes=(size_t)(out-(uint8_t *)actor_crop.post);
}

static const c_view_t *mesh_view(unsigned k) {
    static const c_view_t history={1024,512,0,0,1.f/1024,1.f/512};
    if(k==DOTR_MESH_DISPLAY || k==DOTR_MESH_ACTOR) return &history;
    return k<24 ? &c_views[k] : &b_views[k-24];
}

/* One direct transfer owner. Resume only the selected sheet; never
 * publish a recipe while its last DMA or digest is pending. */
static int prepare_view(unsigned k) {
    unsigned *ready=k<24 ? &scene.ready : &scene.b_ready[(k-24)/32];
    unsigned bit=1u<<(k<24 ? k : (k-24)%32);
    if(*ready&bit) return 0;
    const c_view_t *desc=mesh_view(k);
    pvr_txr_surface_t *s=&scene.view[k];
    if(!s->vram && pvr_txr_surface_alloc(s,desc->width,desc->height,
           desc->rgba==1 ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555,
           desc->rgba==2 ? PVR_TXR_SURFACE_VQ : PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    while(scene.progress<s->byte_size) {
        const dotr_model_extent_t *part=(k<24 ? c_ranges : b_ranges)+desc->first+scene.progress/32768;
        const char *path=k<24 ? "/cd/UI/CEFFECT.PVR" : "/cd/UI/BATMESH.PVR";
        const size_t bytes=k<24 ? C_SCENE_BYTES : B_MESH_BYTES;
#ifdef DOTR_SCENE_BANKS
        int rc=dotr_ready_texture_whole(&scene.read,path,bytes,part,s,scene.progress);
#else
        int rc=dotr_ready_texture_step(&scene.read,path,bytes,part,s,scene.progress);
#endif
        if(rc) return rc;
        scene.progress+=part->logical_bytes;
#ifdef DOTR_SCENE_BANKS
        if(scene.progress<s->byte_size) return -EAGAIN;
#endif
    }
    scene.progress=0;
    *ready|=bit;
    return 0;
}

static int prepare_b_mesh(uint32_t medium,unsigned selector) {
    if(pool.out || ((scene.read.request || scene.progress) && scene.prepared!=selector)) return -EBUSY;
    if(!medium || (pool.medium && medium!=pool.medium)) return -ESTALE;
    for(unsigned i=0;i<sizeof b_recipes/sizeof *b_recipes;++i) {
        const b_recipe_t *r=&b_recipes[i];
        if(((1u<<16)|r->id)!=selector) continue;
        pool.medium=medium;
        scene.prepared=selector;
        scene.recipe=NULL;
        for(unsigned j=0;j<8;++j) {
            if(!r->slots[j]) continue;
            int rc=prepare_view(24+r->slots[j]);
            if(rc) return rc;
        }
        for(unsigned slot=0;slot<16;++slot) {
            if(!(r->common&(1u<<slot))) continue;
            int rc=prepare_view(1+slot);
            if(rc) return rc;
        }
        scene.recipe=r;
        return 0;
    }
    return -ENOTSUP;
}

static int prepare_c_scene(uint32_t medium,unsigned mask) {
    static const uint16_t ids[]={610,17,21,24,35,56,59,61,62,63,505,507,508,512,516,525,529,534,536,537,541,542,543,544,546,548,555,560,600,602,620,621,625};
    unsigned index=((mask>>12)&1023u)-850u;
    if(index>=sizeof(ids)/sizeof(ids[0]) || mask!=dotr_c_scene_mask(ids[index]))
        return -ENOTSUP;
    if(pool.out || ((scene.read.request || scene.progress) && scene.prepared!=ids[index])) return -EBUSY;
    if(!medium || (pool.medium && medium!=pool.medium)) return -ESTALE;
    pool.medium=medium;
    scene.recipe=NULL;
    scene.prepared=ids[index];
    unsigned missing=c_surfaces(scene.prepared)&~scene.ready;
    for(unsigned k=1;k<24;++k) {
        if(!(missing&(1u<<k))) continue;
        int rc=prepare_view(k);
        if(rc) return rc;
    }
    if(scene.prepared!=610) return 0;
    pvr_poly_cxt_t c;
    pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_SRCALPHA;
    c.blend.dst=PVR_BLEND_ONE;
    pvr_poly_compile(&scene.border,&c);
    return 0;
}

static int close_c_scene(void) {
    int rc=dotr_ready_texture_drain(&scene.read);
    if(rc) return rc;
    for(unsigned k=1;k<sizeof scene.view/sizeof *scene.view;++k)
        if(scene.view[k].vram) pvr_txr_surface_release(&scene.view[k]);
    memset(&scene,0,sizeof scene);
    return 0;
}

int dotr_c_scene_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector,
                       dotr_duel_effect_cards_t *cards) {
    if(!cards || cards->count || cards->fragments || (!dotr_c_scene_mask(selector) && !dotr_b_mesh_mask(selector)))
        return -EINVAL;
    if(scene.prepared!=selector || (dotr_b_mesh_mask(selector) ? !scene.recipe : (c_surfaces(selector)&~scene.ready))) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) {
        pool.weather=selector;
        scene.cards=cards;
        scene.material_count=0;
        scene.indexed=0;
        scene.history_color=0;
        scene.bound=false;
        scene.strip_bytes=0;
        cards->offset=out->bytes;
    }
    return rc;
}

void dotr_c_scene_card(const void *source,const void *pose) {
    if(!pool.out || pool.error) return;
    dotr_duel_effect_cards_t *cards=scene.cards;
    if(!cards || cards->fragments || cards->count>=DOTR_EFFECT_CARD_COUNT) {
        pool.error=-EOVERFLOW;
        return;
    }
    dotr_duel_card_draw_t *draw=&cards->cards[cards->count];
    int r=dotr_duel_capture_effect_card_draw(source,pose,draw);
    if(r<0) pool.error=r;
    if(r>0) {
        draw->mode=DOTR_CARD_EFFECT_DRAW;
        ++cards->count;
    }
}

/* The summon splits the actual cached card into 16 by 23 independently
 * moving cells. They form a single draw with one delayed header binding. */
void dotr_practice_c602_scatter(const void *source,const void *pose,const float *matrix,
                               const void *grid,const unsigned char *alpha,float half,unsigned replace) {
    if(!pool.out || pool.error) return;
    dotr_duel_effect_cards_t *cards=scene.cards;
    if(pool.weather!=602 || !cards || cards->count || pool.count || !matrix || !grid || !alpha) {
        pool.error=-EINVAL;
        return;
    }
    dotr_duel_card_draw_t *draw=cards->cards;
    *draw=(dotr_duel_card_draw_t){.mode=replace ? DOTR_CARD_EFFECT_ERASE : DOTR_CARD_EFFECT_ADD};
    pool.error=dotr_duel_capture_card_material(source,pose,&draw->material);
    if(pool.error) return;
    const float us=draw->material.large ? 1.f/256 : (120.f/128)/256;
    const float vs=draw->material.large ? 1.f/512 : (180.f/256)/368;
    const float (*points)[3]=grid;
    const size_t available=pool.out->capacity-pool.out->bytes;
    size_t bytes=sizeof(pvr_poly_hdr_t);
    for(unsigned n=0;n<16*23;++n) {
        if(!replace && !alpha[n]) continue;
        _Alignas(16) float src[4][4],v[4][4];
        for(unsigned i=0;i<4;++i) {
            src[i][0]=points[n][0]+(i&1 ? half : -half);
            src[i][1]=points[n][1]+(i&2 ? -half : half);
            src[i][2]=points[n][2];
        }
        dotr_geom_transform_points(v,matrix,src,4);
        screen_point_t p[4];
        unsigned i=0;
        for(;i<4;++i) {
            p[i]=project_screen(v[i]);
            if(!p[i].q) break;
        }
        if(i<4) continue;
        if(bytes+DOTR_EFFECT_QUAD_BYTES>available) {
            pool.error=-ENOSPC;
            return;
        }
        pvr_vertex_t *dst=(void *)((uint8_t *)pool.packets+bytes);
        for(i=0;i<4;++i)
            dst[i]=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=p[i].x,.y=p[i].y,.z=p[i].q,
                .u=(16*(n%16)+(i&1 ? 15.5f : .5f))*us,
                .v=(16*(n/16)+(i&2 ? 15.5f : .5f))*vs,
                .argb=gain(alpha[n])<<24|0xffffffu};
        bytes+=DOTR_EFFECT_QUAD_BYTES;
    }
    if(bytes>sizeof(pvr_poly_hdr_t)) {
        cards->count=1;
        cards->fragments=true;
        scene.strip_bytes=bytes;
    }
}

void dotr_c_scene_bind(const void *source,const void *pose) {
    if(!pool.out || pool.error) return;
    pool.error=dotr_duel_capture_card_material(source,pose,&scene.card);
    scene.bound=!pool.error;
}

void dotr_c_scene_pose(const void *pose,unsigned depth) {
    if(!pool.out || pool.error) return;
    dotr_duel_effect_cards_t *cards=scene.cards;
    if(!scene.bound || !cards || cards->count>=DOTR_EFFECT_CARD_COUNT) {
        pool.error=-ERANGE;
        return;
    }
    dotr_duel_card_draw_t *draw=&cards->cards[cards->count];
    int r=dotr_duel_capture_bound_card_draw(&scene.card,pose,depth,draw);
    if(r<0) pool.error=r;
    if(r>0) {
        draw->mode=DOTR_CARD_EFFECT_DRAW;
        ++cards->count;
    }
}

/* C610 fixes all row depths to zero. Share the two projected corners
 * across successive bands. A null local table preserves row order. */
void dotr_practice_c610_raster(const void *source,const void *pose,const float *matrix,
                              const void *rows,unsigned alpha,unsigned replace) {
    if(!pool.out || pool.error) return;
    dotr_duel_effect_cards_t *cards=scene.cards;
    if(pool.weather!=610 || !cards || cards->count>1 || cards->fragments ||
       !rows || !matrix || alpha>128 || pool.count) {
        pool.error=-EINVAL;
        return;
    }
    dotr_duel_card_draw_t *draw=&cards->cards[cards->count];
    *draw=(dotr_duel_card_draw_t){.mode=replace ? DOTR_CARD_EFFECT_ERASE : DOTR_CARD_EFFECT_DRAW};
    pool.error=dotr_duel_capture_card_material(source,pose,&draw->material);
    if(pool.error) return;
    const float us=draw->material.large ? 1.f/256 : (120.f/128)/256;
    const float vs=draw->material.large ? 1.f/512 : (180.f/256)/368;
    const float (*grid)[16][3]=rows;
    const size_t available=pool.out->capacity-pool.out->bytes;
    size_t bytes=sizeof(pvr_poly_hdr_t);
    screen_point_t top[2]={{0}};
    for(int r=0;r<=23;++r) {
        float x=grid[r][0][0],y=grid[r][0][1];
        _Alignas(16) float src[2][4]={{x-128,y,0,1},{x+128,y,0,1}},v[2][4];
        dotr_geom_transform_points(v,matrix,src,2);
        screen_point_t lower[]={project_screen(v[0]),project_screen(v[1])};
        if(top[0].q && top[1].q && lower[0].q && lower[1].q) {
            if(bytes+DOTR_EFFECT_QUAD_BYTES>available) {
                pool.error=-ENOSPC;
                return;
            }
            pvr_vertex_t *p=(void *)((uint8_t *)pool.packets+bytes);
            for(unsigned i=0;i<4;++i) {
                screen_point_t a=(i<2 ? top : lower)[i&1];
                p[i]=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=a.x,.y=a.y,.z=0xffffff*0x1p-24f,
                    .u=(i&1 ? 255.5f : .5f)*us,.v=(16*(r-1)+(i&2 ? 15.5f : .5f))*vs,
                    .argb=(gain(alpha)<<24)|0xffffffu};
            }
            bytes+=DOTR_EFFECT_QUAD_BYTES;
        }
        memcpy(top,lower,sizeof top);
    }
    if(bytes>sizeof(pvr_poly_hdr_t)) {
        ++cards->count;
        cards->fragments=true;
        scene.strip_bytes=bytes;
    }
}

void dotr_practice_c610_frame(const float *matrix,const void *points,unsigned alpha) {
    if(!pool.out || pool.error) return;
    if(pool.weather!=610 || pool.count || !scene.cards || !matrix || !points) {
        pool.error=-EINVAL;
        return;
    }
    const float (*inner)[4]=points;
    _Alignas(16) float src[8][4],v[8][4];
    screen_point_t p[8];
    for(unsigned i=0;i<4;++i) {
        for(unsigned j=0;j<3;++j) {
            float x=inner[i][j];
            src[i][j]=x+x/6.f;
            src[i+4][j]=x;
        }
    }
    dotr_geom_transform_points(v,matrix,src,8);
    for(unsigned i=0;i<8;++i) p[i]=project_screen(v[i]);
    /* The last raster tick also raises the border. Its zero-key draw is
     * newer than the card anchor, so insert it before both card layers. */
    unsigned mask=0, count=0;
    for(unsigned k=0;k<4;++k) {
        unsigned prev=(k+3)&3;
        if(p[k].q && p[prev].q && p[k+4].q && p[prev+4].q) {
            mask|=1u<<k;
            ++count;
        }
    }
    if(!count) return;
    size_t bytes=sizeof scene.border+count*DOTR_EFFECT_QUAD_BYTES;
    if(bytes>pool.out->capacity-pool.out->bytes-scene.strip_bytes) {
        pool.error=-ENOSPC;
        return;
    }
    uint8_t *start=(void *)pool.packets;
    dotr_packet_move(start+bytes,start,scene.strip_bytes);
    memcpy(start,&scene.border,sizeof scene.border);
    pvr_vertex_t *dst=(void *)(start+sizeof scene.border);
    for(unsigned k=0;k<4;++k) {
        if(!(mask&(1u<<k))) continue;
        for(unsigned i=0;i<4;++i) {
            screen_point_t q=p[((k-(i&1))&3)+(i>=2 ? 4 : 0)];
            *dst++=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=q.x,.y=q.y,.z=0xffffff*0x1p-24f,
                .argb=(gain(alpha)<<24)|(i>=2 ? 0x803060 : 0)};
        }
    }
    scene.cards->offset+=bytes;
    scene.strip_bytes+=bytes;
}

/* Vertex offsets belong to the module's CPU animation record. No
 * register-list interpreter, DMA chain, or SH-4 scratchpad alias. */
typedef struct {
    unsigned char count,first,stride,color_stride,texture;
} mesh_format_t;
static const mesh_format_t formats[]={
    [DOTR_MESH_LIT]={4,32,24,24,1},
    [DOTR_MESH_SHEET]={4,32,16,0,1},
    [DOTR_MESH_COLOR]={4,24,16,16,0},
    [DOTR_MESH_FLAT]={4,24,8,0,0},
    [DOTR_MESH_TRI]={3,24,16,16,0},
    [DOTR_MESH_LINE]={2,24,16,16,0},
    [DOTR_MESH_SEGMENT]={2,24,8,0,0},
    [DOTR_MESH_SPRITE]={2,32,16,0,1},
    [DOTR_MESH_RECT]={2,24,8,0,0},
    [DOTR_MESH_LIT_TRI]={3,32,24,24,1},
    [DOTR_MESH_HISTORY]={2,32,16,0,1},
};

/* Module records can start on a halfword boundary. Most are word aligned;
 * use SH-4 word loads there, with the same byte representation otherwise. */
typedef uint32_t __attribute__((may_alias)) mesh_word_t;
static inline uint32_t mesh_word(const uint8_t *p) {
    if(!((uintptr_t)p&3)) return *(const mesh_word_t *)p;
    uint32_t v;
    __builtin_memcpy(&v,p,4);
    return v;
}
static inline float mesh_float(uint32_t u) {
    float f;
    __builtin_memcpy(&f,&u,4);
    return f;
}

extern void RhView_GetWorldScreenMatrix(void *matrix);
/* A controller can reuse one projected center for several screen-space
 * quads. Only publish the center and order key after the range test. */
static inline int publish_center(const float v[4],void *out,float *depth,bool clip) {
    float inv=1.f/v[3],x=v[0]*inv,y=v[1]*inv,z=v[2]*inv;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return 0;
    unsigned sx=(unsigned)(x*16),sy=(unsigned)(y*16);
    if(out) dotr_store_projected_xyz(out,sx,sy,(uint32_t)z);
    if(depth) *depth=v[3];
    /* The animation uses a two-screen visibility margin, including the
     * last subpixel. A clipped center still updates the controller's W. */
    return !clip || (sx-22528u<=20480u && sy-25600u<=14336u);
}

static inline int project_center(const void *xyz,const void *matrix,void *out,float *depth,bool clip) {
    _Alignas(16) float view[16],v[4];
    if(!matrix) {
        RhView_GetWorldScreenMatrix(view);
        matrix=view;
    }
    dotr_geom_transform_points(v,matrix,xyz,1);
    return publish_center(v,out,depth,clip);
}

/* The independent sample mask and the short-circuit strip are different:
 * a rejected strip must leave every subsequent controller field alone. */
unsigned dotr_b_mesh_samples(const void *xyz,const void *view,void *first,float *depth,
                             unsigned count,unsigned stride) {
    if(count==1) return project_center(xyz,view,first,depth,false);
    _Alignas(16) float v[4][4];
    if(!count || count>4) return 0;
    dotr_geom_transform_points(v,view,xyz,count);
    unsigned flags=0;
    for(unsigned i=0;i<count;i++)
        if(publish_center(v[i],(uint8_t *)first+i*stride,depth+i,false))
            flags|=1u<<i;
    return flags;
}

int dotr_b_mesh_strip(dotr_mesh_span_t *span,const void *a,const void *b,
                      const void *c,const void *d,const void *view,void *p,float *depth) {
    _Alignas(16) float xyz[4][4],v[4][4];
    unsigned count=c ? 4 : 2;
    dotr_mesh_sample(xyz[0],a);
    dotr_mesh_sample(xyz[1],b);
    if(c) {
        dotr_mesh_sample(xyz[2],c);
        dotr_mesh_sample(xyz[3],d);
    }
    dotr_geom_transform_points(v,view,xyz,count);
    for(unsigned i=0;i<count;i++) {
        screen_point_t pos=project_view(v[i]);
        if(!pos.q) return 0;
        span->v[i][0]=pos.x;
        span->v[i][1]=pos.y;
        span->v[i][2]=pos.q;
        span->v[i][3]=depth[i]=v[i][3];
    }
    ((dotr_mesh_t *)p)->perspective=1;
    return 1;
}

unsigned dotr_b_mesh_anchor(const void *xyz,const void *view,void *anchor,float *depth) {
    _Alignas(16) float v[4];
    dotr_geom_transform_points(v,view,xyz,1);
    float q=1.f/v[3], x=v[0]*q, y=v[1]*q, z=v[2]*q;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return 0;
    *depth=v[3];
    if(anchor) {
        int sx=(int)x-1728,sy=(int)y-1824;
        float pixel[4]={sx<0 ? 0 : sx>640 ? 640 : sx,
                        sy<0 ? 0 : sy>448 ? 448 : sy,(float)(int)z,1.f};
        __builtin_memcpy(anchor,pixel,sizeof pixel);
    }
    return (unsigned)z;
}

unsigned dotr_mesh_span_project(float (*dst)[4],const void *xyz,const void *view,
                                float *depth,unsigned count) {
    _Alignas(16) float camera[16],v[4][4];
    if(!view) {
        RhView_GetWorldScreenMatrix(camera);
        view=camera;
    }
    unsigned mask=0;
    dotr_geom_transform_points(v,view,xyz,count);
    for(unsigned i=0;i<count;++i) {
        screen_point_t pos=project_view(v[i]);
        if(!pos.q) continue;
        dst[i][0]=pos.x;
        dst[i][1]=pos.y;
        dst[i][2]=pos.q;
        dst[i][3]=v[i][3];
        if(depth) depth[i]=v[i][3];
        mask|=1u<<i;
    }
    return mask;
}

static inline bool in_particle_window(float x,float y) {
    return x>=1408.f && x<2688.0625f && y>=1600.f && y<2496.0625f;
}

int dotr_b_mesh_center(const void *xyz,const void *matrix,dotr_mesh_center_t *out) {
    _Alignas(16) float v[4];
    dotr_geom_transform_points(v,matrix,xyz,1);
    screen_point_t pos=project_view(v);
    if(!pos.q || !in_particle_window(pos.x,pos.y)) return 0;
    *out=(dotr_mesh_center_t){pos.x,pos.y,pos.q,v[3]};
    return 1;
}

int dotr_b_mesh_visible(const void *xyz,const void *matrix,void *out,float *depth) {
    return project_center(xyz,matrix,out,depth,true);
}

void dotr_b_mesh_frame(void *rect,int index,unsigned layout) {
    /* Width, height, log2(columns), frame count. No SH-4 division. */
    static const uint8_t cell[][4]={
        {32,32,2,8},{32,32,1,8},{32,32,2,16},{32,64,3,8},{64,64,1,2},
        {64,64,1,4},{32,128,0,1},{128,64,0,1},{128,128,0,1},{64,64,0,1}
    };
    int sides[4]={0};
    if(layout<sizeof cell/sizeof *cell) {
        const uint8_t *c=cell[layout];
        if((unsigned)index<c[3]) {
            unsigned col=index&((1u<<c[2])-1),row=(unsigned)index>>c[2];
            sides[0]=c[0]*col;
            sides[1]=sides[0]+c[0];
            sides[2]=c[1]*row;
            sides[3]=sides[2]+c[1];
        }
    }
    memcpy((char *)rect+8,sides,sizeof sides);
}

void dotr_b_mesh_tile(void *p,const void *rect,unsigned surface) {
    dotr_mesh_t *m=p;
    unsigned stride=m->layout==DOTR_MESH_LIT ? 24 : 16;
    int sides[4];
    memcpy(sides,(const char *)rect+8,sizeof sides);
    dotr_mesh_surface(m,surface,1);
    dotr_b_bounds(m,rect);
    dotr_mesh_texels(m);
    m->blend=dotr_b_blend(rect);
    for(unsigned i=0;i<4;++i) {
        uint16_t uv[2]={(unsigned)sides[i&1]<<4,(unsigned)sides[2+(i>>1)]<<4};
        memcpy((uint8_t *)p+24+i*stride,uv,sizeof uv);
    }
}

/* Category 4:15, repeat from column 160 in a 16-wide strip.
 * The vertical half (or full sheet) is selected independently per wave. */
void dotr_b_mesh_wave(void *p,const void *rect,unsigned mask,unsigned span) {
    int sides[4];
    memcpy(sides,(const char *)rect+8,sizeof sides);
    if(!scene.recipe || mask!=(scene.recipe->id==128 ? 3u : 7u) || sides[0]!=160 || sides[2]<0 || sides[3]>128 || sides[2]>=sides[3]) {
        pool.error=-EINVAL;
        return;
    }
    dotr_mesh_surface(p,6,1);
    dotr_mesh_blend(p,dotr_b_blend(rect));
    dotr_b_mesh_wrap(p,2);
    for(unsigned i=0;i<4;++i) {
        float uv[2]={i&1 ? (int)span*(1.f/16) : 0.f,
                     (i<2 ? sides[2]+.5f : sides[3]-.5f)*(1.f/128)};
        memcpy((uint8_t *)p+24+i*24,uv,sizeof uv);
    }
}

/* These scene triggers only consume the accepted W, never a screen vertex. */
void dotr_b_mesh_depth(const void *point,float *depth) {
    project_center(point,NULL,NULL,depth,false);
}

static int mesh_transform(const void *points,const void *matrix,void *p,float v[4][4]) {
    dotr_mesh_t *m=p;
    if(!m || !points || !m->layout || m->layout>=DOTR_MESH_LIMIT) {
        pool.error=-EINVAL;
        return 0;
    }
    _Alignas(16) float view[16];
    if(!matrix) {
        RhView_GetWorldScreenMatrix(view);
        matrix=view;
    }
    /* The SH-4 point transform supplies W=1 without writing into the
     * caller's positions (which can also be live animation state). */
    dotr_geom_transform_points(v,matrix,points,formats[m->layout].count);
    return 1;
}

int dotr_mesh_prepare(dotr_mesh_span_t *span,const void *xyz,const void *matrix,void *p,float *depth) {
    float (*v)[4]=span->v;
    if(!mesh_transform(xyz,matrix,p,v)) return 0;
    dotr_mesh_t *m=p;
    unsigned count=formats[m->layout].count;
    float sum=0;
    for(unsigned i=0;i<count;++i) {
        screen_point_t pos=project_view(v[i]);
        if(!pos.q) return 0;
        sum+=v[i][3];
        v[i][0]=pos.x;
        v[i][1]=pos.y;
        v[i][2]=pos.q;
    }
    m->perspective=1;
    if(depth) *depth=sum/count;
    return 1;
}

/* Sample the reflected image in integer texels. Only the first corner
 * moves in the animated hexagon; the remaining corners stay pinned. */
void dotr_b_mesh_window(const dotr_mesh_span_t *span,void *p,int dx,int dy) {
    const mesh_format_t *fmt=&formats[((dotr_mesh_t *)p)->layout];
    for(unsigned i=0;i<fmt->count;++i) {
        int x=(int)span->v[i][0]-1728+(i ? 0 : dx);
        int y=(int)span->v[i][1]-1824+(i ? 0 : dy);
        x=x<1 ? 1 : x>639 ? 639 : x;
        y=y<1 ? 1 : y>447 ? 447 : y;
        uint32_t uv=(x<<4)|(y<<20);
        __builtin_memcpy((uint8_t *)p+fmt->first+i*fmt->stride-8,&uv,4);
    }
}

int dotr_b_mesh_facing(const dotr_mesh_span_t *span) {
    const float (*v)[4]=span->v;
    return (v[1][0]-v[0][0])*(v[2][1]-v[0][1]) <
           (v[1][1]-v[0][1])*(v[2][0]-v[0][0]);
}

static int gather_corners(float points[][4],const void *a,const void *b,const void *c,
                          const void *d,const void *p) {
    const dotr_mesh_t *m=p;
    if(!m || !m->layout || m->layout>=DOTR_MESH_LIMIT ||
       formats[m->layout].count!=(d ? 4 : 3)) {
        pool.error=-EINVAL;
        return 0;
    }
    memcpy(points[0],a,12);
    memcpy(points[1],b,12);
    memcpy(points[2],c,12);
    if(d) memcpy(points[3],d,12);
    return 1;
}

int dotr_b_mesh_prepare_corners(dotr_mesh_span_t *span,const void *a,const void *b,
                                const void *c,const void *d,const void *matrix,void *p,float *depth) {
    _Alignas(16) float points[4][4];
    return gather_corners(points,a,b,c,d,p) && dotr_mesh_prepare(span,points,matrix,p,depth);
}

void dotr_b_mesh_draw_corners(const void *a,const void *b,const void *c,const void *d,
                              const void *matrix,void *p,float *depth,enum dotr_mesh_order order) {
    _Alignas(16) float points[4][4];
    if(gather_corners(points,a,b,c,d,p))
        dotr_b_mesh_draw(points,matrix,p,depth,order);
}

/* Headers are copied into the retained span. Resolve a sampler only
 * once per invocation, after the final texture transfer is retired. */
static int c_material(const dotr_mesh_t *m,bool textured) {
    unsigned surface=textured ? m->surface : 0;
    unsigned filter=m->filter|(m->reserved<<1);
    bool display=surface==DOTR_MESH_DISPLAY;
    bool actor=surface==DOTR_MESH_ACTOR;
    if(actor) {
        if(!actor_recorded || !actor_crop.image || (m->blend==DOTR_MESH_MASK && !actor_crop.mask))
            return -ESTALE;
        if(m->blend!=DOTR_MESH_ADD && m->blend!=DOTR_MESH_DARK &&
           m->blend!=DOTR_MESH_OVER && m->blend!=DOTR_MESH_COPY &&
           m->blend!=DOTR_MESH_MASK) return -ENOTSUP;
    } else if(display) {
        if(!scene.recipe || !bound_feedback) return -ESTALE;
        if(!bound_feedback->image.vram && pvr_txr_surface_alloc(&bound_feedback->image,640,512,
                PVR_TXR_SURFACE_RGB565,PVR_TXR_SURFACE_STRIDE,false)<0)
            return errno ? -errno : -ENOMEM;
    } else if(textured && scene.recipe) {
        if(surface>=9 && surface<=24 && (scene.recipe->common&(1u<<(surface-9))))
            surface-=8;
        else if(surface && surface<=8 && scene.recipe->slots[surface-1])
            surface=24+scene.recipe->slots[surface-1];
        else return -ESTALE;
    } else if(textured && (!surface || surface>=24 ||
       !(scene.ready&c_surfaces(pool.weather)&(1u<<surface)))) return -ESTALE;
    unsigned i=0;
    for(;i<scene.material_count;++i) {
        const c_sampler_t *s=&scene.samplers[i];
        if(s->surface==surface && s->filter==filter && s->blend==m->blend &&
           (!actor || s->address==(m->blend==DOTR_MESH_MASK ? actor_crop.mask : actor_crop.image)->vram))
            return (int)i;
    }
    if(i==C_MATERIALS) return -ENOSPC;
    /* Reuse the last verified header at this ordinal. Active ordinals
     * stay immutable through finish. Surface formats are fixed by handle;
     * recheck VRAM placement and clear the key before overwriting a header. */
    c_sampler_t *prior=&scene.samplers[i];
    const pvr_txr_surface_t *image=actor ?
        (m->blend==DOTR_MESH_MASK ? actor_crop.mask : actor_crop.image) : display ? &bound_feedback->image : surface ? &scene.view[surface] : NULL;
    pvr_ptr_t address=image ? image->vram : NULL;
    if(!actor && prior->valid && prior->surface==surface && prior->filter==filter &&
       prior->blend==m->blend && prior->address==address) {
        ++scene.material_count;
        return (int)i;
    }
    prior->valid=0;
    pvr_poly_cxt_t c;
    if(surface) {
        const pvr_txr_surface_t *view=image;
        unsigned fmt=pvr_txr_surface_pvr_format(view);
        if(fmt==UINT32_MAX) return -EBADMSG;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,fmt,actor ? image->width : mesh_view(surface)->width,
                         actor ? image->height : mesh_view(surface)->height,
                         view->vram,m->filter ? PVR_FILTER_BILINEAR : PVR_FILTER_NONE);
        c.txr.env=(display || actor) ? PVR_TXRENV_MODULATE : PVR_TXRENV_MODULATEALPHA;
        if(display || actor) c.txr.alpha=PVR_TXRALPHA_DISABLE;
        c.txr.uv_clamp=m->reserved==2 ? PVR_UVCLAMP_V :
                       m->reserved==3 ? PVR_UVCLAMP_U :
                       m->reserved ? 0 : PVR_UVCLAMP_UV;
    } else pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
    c.gen.shading=PVR_SHADE_GOURAUD;
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.blend.src=PVR_BLEND_SRCALPHA;
    c.blend.dst=PVR_BLEND_ONE;
    if(!actor && m->blend==DOTR_MESH_OVER) c.blend.dst=PVR_BLEND_INVSRCALPHA;
    if(m->blend==DOTR_MESH_DIFFERENCE) {
        c.blend.src=PVR_BLEND_ONE;
        c.blend.dst=PVR_BLEND_SRCALPHA;
    }
    if(m->blend==DOTR_MESH_INVERT) {
        c.blend.src=PVR_BLEND_INVDESTCOLOR;
        c.blend.dst=PVR_BLEND_ZERO;
    }
    if(m->blend==DOTR_MESH_COPY) {
        c.blend.src=PVR_BLEND_ONE;
        c.blend.dst=actor ? PVR_BLEND_ONE : PVR_BLEND_ZERO;
    }
    /* PVR has no reverse subtract; attenuate the destination by the
     * source contribution instead of inverting the effect into a glow. */
    if(m->blend==DOTR_MESH_DARK || m->blend==DOTR_MESH_MASK) {
        c.blend.src=PVR_BLEND_ZERO;
        c.blend.dst=PVR_BLEND_INVDESTCOLOR;
    }
    pvr_poly_compile(&scene.headers[i],&c);
    uint32_t words[8];
    memcpy(words,&scene.headers[i],sizeof words);
    if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
    *prior=(c_sampler_t){surface,filter,m->blend,1,address};
    ++scene.material_count;
    return (int)i;
}

static float mesh_limit(float v,float lo,float hi) {
    return v<lo ? lo : v>hi ? hi : v;
}

static inline __attribute__((always_inline)) void mesh_texel(const dotr_mesh_t *m,
        const c_view_t *view,const uint8_t *st,pvr_vertex_t *v,bool crop) {
    uint32_t uv=mesh_word(st);
    float x=(uv&16383)/16.f,y=((uv>>16)&16383)/16.f;
    if(crop) {
        x=mesh_limit(x,m->bounds[0]+.5f,m->bounds[0]+m->bounds[2]-.5f);
        y=mesh_limit(y,m->bounds[1]+.5f,m->bounds[1]+m->bounds[3]-.5f);
    }
    v->u=x*view->du;
    v->v=y*view->dv;
}

static void mesh_uv(const dotr_mesh_t *m,const c_view_t *view,const uint8_t *st,pvr_vertex_t *v) {
    if(!m->texels) {
        v->u=mesh_float(mesh_word(st));
        v->v=mesh_float(mesh_word(st+4));
        /* Sprite ribbons supply U/W and V/W beside their reciprocal W.
         * Recover texture coordinates before the PVR perspective divide. */
        if(scene.recipe && m->layout==DOTR_MESH_LIT && !m->perspective) {
            float q=mesh_float(mesh_word(st-4));
            if(q>0 && q!=1.f) {
                float w=1.f/q;
                v->u*=w;
                v->v*=w;
                if(v->z<0xfffff8*0x1p-24f) v->z=q;
            }
        }
        if(m->crop) {
            v->u=mesh_limit(v->u,(m->bounds[0]+.5f)*view->du,(m->bounds[0]+m->bounds[2]-.5f)*view->du);
            v->v=mesh_limit(v->v,(m->bounds[1]+.5f)*view->dv,(m->bounds[1]+m->bounds[3]-.5f)*view->dv);
        }
        return;
    }
    mesh_texel(m,view,st,v,m->crop);
}

static uint32_t mesh_color(const uint8_t *rgba,bool textured,bool subtract) {
    unsigned a=gain(rgba[3]);
    unsigned r=textured ? gain(rgba[0]) : rgba[0];
    unsigned g=textured ? gain(rgba[1]) : rgba[1];
    unsigned b=textured ? gain(rgba[2]) : rgba[2];
    if(subtract) {
        r=(r*a+127)/255;
        g=(g*a+127)/255;
        b=(b*a+127)/255;
    }
    return a<<24|r<<16|g<<8|b;
}

/* Replay from the last displayed buffer. Retain the crop and tint, never
 * an address into a framebuffer that may be replaced before submission. */
static void c_history(const uint8_t *bytes) {
    if(!bytes[19]) return;
    if(scene.history_color) {
        pool.error=-ENOTSUP;
        return;
    }
    float *rect=scene.history_rect;
    memcpy(rect,bytes+24,8);
    memcpy(rect+2,bytes+40,8);
    for(unsigned i=0;i<4;++i) {
        rect[i]*=i&1 ? 512.f : 1024.f;
    }
    if(!(rect[2]>rect[0] && rect[3]>rect[1])) {
        pool.error=-EINVAL;
        return;
    }
    scene.history_color=mesh_color(bytes+16,true,false);
}

uint32_t dotr_c_scene_history(float rect[4]) {
    if(!scene.history_color || (!dotr_c_scene_mask(pool.weather) && !dotr_b_mesh_mask(pool.weather))) return 0;
    memcpy(rect,scene.history_rect,sizeof scene.history_rect);
    return scene.history_color;
}

void dotr_b_previous_frame(const unsigned char bgra[4]) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    if(!pool.out || pool.error || !bgra[3]) return;
    if(scene.history_color) {
        pool.error=-ENOTSUP;
        return;
    }
    const unsigned char rgba[4]={bgra[2],bgra[1],bgra[0],bgra[3]};
    const float rect[4]={0,0,640,448};
    __builtin_memcpy(scene.history_rect,rect,sizeof rect);
    scene.history_color=mesh_color(rgba,true,false);
}

/* The model is rendered into a tight RGB565 target. Intersect the authored
 * screen-space triangles with that target in logical texture coordinates;
 * clamping without clipping smears the silhouette into the clear area. */
typedef struct {
    float x,y,u,v;
    uint32_t color;
} shot_corner_t;

static unsigned shot_clip(const shot_corner_t *src,unsigned n,shot_corner_t *dst,
                          bool vertical,float edge,float sign) {
    if(!n) return 0;
    unsigned count=0;
    const shot_corner_t *a=&src[n-1];
    float da=sign*((vertical ? a->v : a->u)-edge);
    for(unsigned i=0;i<n;++i) {
        const shot_corner_t *b=src+i;
        float db=sign*((vertical ? b->v : b->u)-edge);
        if((da<0 && db>0) || (da>0 && db<0)) {
            float t=da/(da-db);
            uint32_t c=a->color;
            if(c!=b->color) {
                c=0;
                for(unsigned shift=0;shift<32;shift+=8) {
                    int lo=(a->color>>shift)&255,hi=(b->color>>shift)&255;
                    c|=(unsigned)(lo+(hi-lo)*t+.5f)<<shift;
                }
            }
            dst[count++]=(shot_corner_t){
                a->x+t*(b->x-a->x),a->y+t*(b->y-a->y),
                a->u+t*(b->u-a->u),a->v+t*(b->v-a->v),c};
        }
        if(db>=0) dst[count++]=*b;
        a=b;
        da=db;
    }
    return count;
}

/* Three corners plus at most one crossing vertex per plane. */
static void shot_triangle(const pvr_vertex_t *v,unsigned key,unsigned material) {
    shot_corner_t a[7],b[7];
    unsigned any=0,common=15;
    float z=v[0].z;
    for(unsigned i=0;i<3;++i) {
        a[i]=(shot_corner_t){v[i].x,v[i].y,
            v[i].u*1024-actor_crop.x,v[i].v*512+16-actor_crop.y,v[i].argb};
        if(v[i].z!=z) {
            pool.error=-ENOTSUP;
            return;
        }
        unsigned code=(a[i].u<0) | ((a[i].u>(int)actor_crop.width)<<1) |
                      ((a[i].v<0)<<2) | ((a[i].v>(int)actor_crop.height)<<3);
        any|=code;
        common&=code;
    }
    if(common) return;
    unsigned n=3;
    if(any) {
        n=shot_clip(a,n,b,false,0,1);
        n=shot_clip(b,n,a,false,(int)actor_crop.width,-1);
        n=shot_clip(a,n,b,true,0,1);
        n=shot_clip(b,n,a,true,(int)actor_crop.height,-1);
        if(n<3) return;
    }
    const float du=1.f/(actor_crop.image->width<<actor_crop.shift_x);
    const float dv=1.f/(actor_crop.image->height<<actor_crop.shift_y);
    const float hx=.5f*(1<<actor_crop.shift_x),hy=.5f*(1<<actor_crop.shift_y);
    for(unsigned j=2;j<n;++j) {
        if(!sh4der_tri_area_px_ok(a[0].x,a[0].y,a[j-1].x,a[j-1].y,a[j].x,a[j].y,1.f/256)) continue;
        if(pool.count>=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES) {
            pool.error=-ENOSPC;
            return;
        }
        pvr_vertex_t *out=((orbit_quad_t *)pool.packets)[pool.count++].v;
        for(unsigned i=0;i<3;++i) {
            const shot_corner_t *p=&a[i ? j-2+i : 0];
            out[i]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=p->x,.y=p->y,.z=z,
                .u=mesh_limit(p->u,hx,(int)actor_crop.width-hx)*du,
                .v=mesh_limit(p->v,hy,(int)actor_crop.height-hy)*dv,.argb=p->color};
        }
        out[3]=out[2];
        out[3].flags=PVR_CMD_VERTEX_EOL;
        out[0].oargb=key>DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : key;
        out[1].oargb=material;
    }
}

/* Preserve either orientation. Clip the two intervals together, not
 * the UVs alone: moving the edge also moves its projected coordinate. */
static bool shot_interval(float *a,float *b,float *s,float *t,
                          float start,float extent,int dimension,unsigned shift) {
    const float scale=1.f/(dimension<<shift),half=.5f*(1<<shift);
    float lo=*s-start,hi=*t-start;
    if((lo<0 && hi<0) || (lo>extent && hi>extent))
        return false;
    float u=mesh_limit(lo,0,extent),v=mesh_limit(hi,0,extent);
    if(u!=lo || v!=hi) {
        float slope=(*b-*a)/(hi-lo);
        *a+=(u-lo)*slope;
        *b+=(v-hi)*slope;
    }
    *s=mesh_limit(u,half,extent-half)*scale;
    *t=mesh_limit(v,half,extent-half)*scale;
    return *a!=*b;
}

static bool shot_sprite(pvr_vertex_t *v) {
    const dotr_battle_crop_t *c=&actor_crop;
    v[0].u*=1024; v[1].u*=1024;
    v[0].v*=512; v[1].v*=512;
    return shot_interval(&v[0].x,&v[1].x,&v[0].u,&v[1].u,
                         c->x,(int)c->width,c->image->width,c->shift_x) &&
           shot_interval(&v[0].y,&v[1].y,&v[0].v,&v[1].v,
                         c->y-16,(int)c->height,c->image->height,c->shift_y);
}

static void shot_composite(const dotr_mesh_t *mesh, unsigned first) {
    if(pool.error || pool.count==first ||
       (mesh->blend!=DOTR_MESH_OVER && mesh->blend!=DOTR_MESH_COPY)) return;
    const unsigned n=pool.count-first;
    if(n>(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES-pool.count) {
        pool.error=-ENOSPC;
        return;
    }
    if(!actor_crop.mask) {
        int rc=actor_crop.prepare_mask ?
            actor_crop.prepare_mask(capture_context,&actor_crop.mask) : -ENOTSUP;
        if(rc) {
            pool.error=rc;
            return;
        }
    }
    if(!actor_crop.mask || !actor_crop.mask->vram ||
       actor_crop.mask->width!=actor_crop.image->width ||
       actor_crop.mask->height!=actor_crop.image->height) {
        pool.error=-ESTALE;
        return;
    }
    dotr_mesh_t coverage=*mesh;
    coverage.blend=DOTR_MESH_MASK;
    int material=c_material(&coverage,true);
    if(material<0) {
        pool.error=material;
        return;
    }
    /* Group end preserves pair order. First attenuate the destination
     * under the silhouette; then add the color over the black backing.
     * Expand backwards so clipping can still fan out in place. */
    orbit_quad_t *q=(orbit_quad_t *)pool.packets+first;
    for(unsigned i=n;i--;) {
        q[2*i+1]=q[i];
        q[2*i]=q[2*i+1];
        q[2*i].v[1].oargb=material;
        for(unsigned j=0;j<4;++j) {
            unsigned a=mesh->blend==DOTR_MESH_COPY ? 255 : q[2*i+1].v[j].argb>>24;
            q[2*i].v[j].argb=0xff000000u | (a*0x010101u);
        }
    }
    pool.count+=n;
}

static inline bool scene_commit_quad(pvr_vertex_t *dst,unsigned key,unsigned material) {
    /* 12.4 screen coordinates: the smallest nonzero doubled area is
     * 1/256 pixel². A collapsed first triangle need not collapse the strip. */
    if(!sh4der_tri_area_px_ok(dst[0].x,dst[0].y,dst[1].x,dst[1].y,dst[2].x,dst[2].y,1.f/256) &&
       !sh4der_tri_area_px_ok(dst[1].x,dst[1].y,dst[2].x,dst[2].y,dst[3].x,dst[3].y,1.f/256)) return false;
    dst[3].flags=PVR_CMD_VERTEX_EOL;
    dst[0].oargb=key>DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : key;
    dst[1].oargb=material;
    ++pool.count;
    return true;
}

static inline pvr_vertex_t beam_vertex(const float *p,float u,float v,uint32_t color) {
    return (pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=p[0]-pool.x,.y=p[1]-pool.y,
                          .z=p[2],.u=u,.v=v,.argb=color};
}

/* Keep one independently sorted quad per face. The two rings share a
 * sampler, crop and pair of colors, so resolve those once per visible row.
 * Only the column index wraps at the seam, never the right-hand U. */
void dotr_c_scene_beam_row(const dotr_beam_row_t *row,const float lo[][4],
                           const float hi[][4],unsigned valid) {
    const unsigned mask=(1u<<DOTR_BEAM_SIDES)-1;
    valid&=mask;
    unsigned faces=valid&((valid>>1)|(valid<<(DOTR_BEAM_SIDES-1)));
    if(!faces || !pool.out || pool.error) return;
    const dotr_mesh_t *m=&row->mesh;
    if(!scene.cards || scene.strip_bytes || m->layout!=DOTR_MESH_LIT ||
       !m->texels || !m->crop || m->surface>=DOTR_MESH_ACTOR || m->blend>DOTR_MESH_DARK) {
        pool.error=-EINVAL;
        return;
    }
    bool dark=m->blend==DOTR_MESH_DARK;
    const float left=pool.x-1.f,right=pool.x+641.f;
    const float top=pool.y-17.f,bottom=pool.y+481.f;
    int material=-1;
    float u0=0,u1=0,du=0,v0=0,v1=0;
    unsigned c0=0,c1=0;
    const unsigned capacity=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES;
    for(unsigned j=0;faces;++j,faces>>=1) {
        if(!(faces&1)) continue;
        unsigned k=(j+1)%DOTR_BEAM_SIDES;
        const float *a=lo[j],*b=hi[j],*c=lo[k],*d=hi[k];
        if(!dark && ((a[0]<left && b[0]<left && c[0]<left && d[0]<left) ||
                     (a[0]>right && b[0]>right && c[0]>right && d[0]>right) ||
                     (a[1]<top && b[1]<top && c[1]<top && d[1]<top) ||
                     (a[1]>bottom && b[1]>bottom && c[1]>bottom && d[1]>bottom))) continue;
        if(material<0) {
            material=c_material(m,true);
            if(material<0) { pool.error=material; return; }
            const c_view_t *view=mesh_view(scene.samplers[material].surface);
            du=view->du;
            u0=m->bounds[0]+.5f;
            u1=m->bounds[0]+m->bounds[2]-.5f;
            const float low=m->bounds[1]+.5f,high=m->bounds[1]+m->bounds[3]-.5f;
            v0=mesh_limit(row->v[0]&1023,low,high)*view->dv;
            v1=mesh_limit(row->v[1]&1023,low,high)*view->dv;
            c0=mesh_color(row->rgba[0],true,dark);
            c1=mesh_color(row->rgba[1],true,dark);
        }
        if(pool.count>=capacity) { pool.error=-ENOSPC; return; }
        const float s=mesh_limit((j*row->u_step)&1023,u0,u1)*du;
        const float t=mesh_limit(((j+1)*row->u_step)&1023,u0,u1)*du;
        pvr_vertex_t *dst=(pvr_vertex_t *)pool.packets+pool.count*4;
        dst[0]=beam_vertex(a,s,v0,c0);
        dst[1]=beam_vertex(b,s,v1,c1);
        dst[2]=beam_vertex(c,t,v0,c0);
        dst[3]=beam_vertex(d,t,v1,c1);
        float depth=d[3]+(c[3]+(a[3]+b[3]));
        scene_commit_quad(dst,(unsigned)(depth*.25f),material);
    }
}

static void scene_emit(const void *vertices,unsigned key,const float native[][4]) {
    const dotr_mesh_t *m=vertices;
    if(!pool.out || pool.error) return;
    if(!m || !scene.cards || !m->layout || m->layout>=DOTR_MESH_LIMIT ||
       scene.strip_bytes) {
        pool.error=-EINVAL;
        return;
    }
    if(m->blend==DOTR_MESH_KEEP) return;
    if(m->surface==DOTR_MESH_ACTOR && actor_recorded && !actor_crop.image) return;
    const uint8_t *bytes=vertices;
    if(m->layout==DOTR_MESH_HISTORY) {
        c_history(bytes);
        return;
    }
    /* Only independent textured quads have four projected corners
     * with no later expansion or framebuffer sampling. A shared outside
     * edge rejects both triangles, even if the strip crosses the seam.
     * Retain a pixel beyond the entire display, including the bars. */
    if(m->layout==DOTR_MESH_LIT && m->surface<DOTR_MESH_ACTOR &&
       m->blend<=DOTR_MESH_COPY) {
        const float left=pool.x-1.f, right=pool.x+641.f;
        const float top=pool.y-17.f, bottom=pool.y+481.f;
        if((native[0][0]<left && native[1][0]<left && native[2][0]<left && native[3][0]<left) ||
           (native[0][0]>right && native[1][0]>right && native[2][0]>right && native[3][0]>right) ||
           (native[0][1]<top && native[1][1]<top && native[2][1]<top && native[3][1]<top) ||
           (native[0][1]>bottom && native[1][1]>bottom && native[2][1]>bottom && native[3][1]>bottom))
            return;
    }
    const mesh_format_t *fmt=&formats[m->layout];
    int material=c_material(m,fmt->texture);
    if(material<0) {
        pool.error=material;
        return;
    }
    if(pool.count>=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES) {
        pool.error=-ENOSPC;
        return;
    }
    const c_view_t *view=fmt->texture ? mesh_view(scene.samplers[material].surface) : NULL;
    pvr_vertex_t *dst=(pvr_vertex_t *)pool.packets+pool.count*4;
    /* Beam and particle quads use four 24-byte colored corners.
     * Keep the crop and fixed-point UV path independent of sprite,
     * feedback and perspective layout decisions inside the loop. */
    if(m->layout==DOTR_MESH_LIT && m->texels && m->crop &&
       m->surface<DOTR_MESH_ACTOR && m->blend<=DOTR_MESH_COPY) {
        for(unsigned i=0;i<4;++i) {
            const uint8_t *color=bytes+16+formats[DOTR_MESH_LIT].color_stride*i;
            if(!(native[i][2]>0.f)) return;
            dst[i].flags=PVR_CMD_VERTEX;
            dst[i].x=native[i][0]-pool.x;
            dst[i].y=native[i][1]-pool.y;
            dst[i].z=native[i][2];
            dst[i].argb=mesh_color(color,true,false);
            dst[i].oargb=0;
            mesh_texel(m,view,color+8,dst+i,true);
        }
    } else for(unsigned i=0;i<fmt->count;++i) {
        const uint8_t *point=bytes+fmt->first+i*fmt->stride;
        screen_point_t pos={native[i][0]-pool.x,native[i][1]-pool.y,native[i][2]};
        if(!(pos.q>0.f)) return;
        dst[i]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=pos.x,.y=pos.y,.z=pos.q,
            .argb=i && !fmt->color_stride ? dst[0].argb :
                mesh_color(bytes+16+fmt->color_stride*i,fmt->texture,m->blend==DOTR_MESH_DARK)};
        if(fmt->texture) mesh_uv(m,view,point-8,dst+i);
        if(m->surface==DOTR_MESH_DISPLAY) {
            dst[i].u=mesh_limit(dst[i].u,.5f/1024,639.5f/1024);
            dst[i].v=mesh_limit(dst[i].v,.5f/512,447.5f/512);
        }
    }
    const unsigned first=pool.count;
    if(m->surface==DOTR_MESH_ACTOR) {
        if(fmt->count==3) {
            shot_triangle(dst,key,material);
            shot_composite(m,first);
            return;
        }
        if(fmt->count==4) {
            /* The crop can expand either half. Save both before the
             * first triangle reuses the packet cursor. */
            pvr_vertex_t second[3]={dst[2],dst[1],dst[3]};
            shot_triangle(dst,key,material);
            if(!pool.error) shot_triangle(second,key,material);
            shot_composite(m,first);
            return;
        }
        if(m->layout!=DOTR_MESH_SPRITE) {
            pool.error=-ENOTSUP;
            return;
        }
        if(!shot_sprite(dst)) return;
    }
    if(m->layout==DOTR_MESH_LINE || m->layout==DOTR_MESH_SEGMENT) {
        /* Expand a one-pixel segment along its minor axis. */
        bool horizontal=shz_fabsf(dst[1].x-dst[0].x)>shz_fabsf(dst[1].y-dst[0].y);
        for(unsigned i=0;i<2;++i) {
            dst[i+2]=dst[i];
            if(horizontal) { dst[i].y-=.5f; dst[i+2].y+=.5f; }
            else { dst[i].x-=.5f; dst[i+2].x+=.5f; }
        }
    } else if(fmt->count==2) {
        dst[3]=dst[1];
        dst[2]=dst[0];
        dst[1].y=dst[0].y;
        dst[1].v=dst[0].v;
        dst[2].y=dst[3].y;
        dst[2].v=dst[3].v;
        dst[0].z=dst[2].z=dst[3].z;
    } else if(fmt->count==3) dst[3]=dst[2];
    if(!scene_commit_quad(dst,key,material)) return;
    if(m->surface==DOTR_MESH_ACTOR) shot_composite(m,first);
    /* Grouped solid masks: max(0,(source-destination)*alpha).
     * First clamp 1-source*alpha+destination*alpha, then invert. Keep
     * both records adjacent through the ordered group's reversal. */
    if(m->blend==DOTR_MESH_DIFFERENCE) {
        if(m->layout!=DOTR_MESH_RECT || !scene.recipe) {
            pool.error=-EINVAL;
            return;
        }
        dotr_mesh_t invert={.layout=DOTR_MESH_RECT,.blend=DOTR_MESH_INVERT};
        int index=c_material(&invert,false);
        if(index<0 || pool.count>=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES) {
            pool.error=index<0 ? index : -ENOSPC;
            return;
        }
        uint32_t tint=mesh_color(bytes+16,false,true)^0x00ffffffu;
        pvr_vertex_t *next=((orbit_quad_t *)pool.packets)[pool.count++].v;
        for(unsigned i=0;i<4;++i) {
            next[i]=dst[i];
            next[i].argb=0xffffffffu;
            dst[i].argb=tint;
        }
        next[1].oargb=index;
    }
}

/* Fused draws have no intermediate module consumer. Reuse the transformed
 * positions for PVR XY and reciprocal depth, without a packed round trip. */
void dotr_c_scene_draw(void *points,const void *matrix,void *p,float *depth,enum dotr_mesh_order order) {
    dotr_mesh_span_t span;
    float mean;
    if(!dotr_mesh_prepare(&span,points,matrix,p,&mean)) return;
    if(depth) *depth=mean;
    bool twice=(order&DOTR_DRAW_TWICE)!=0;
    order=(enum dotr_mesh_order)(order&~DOTR_DRAW_TWICE);
    if(order==DOTR_ORDER_FRONT || order==DOTR_ORDER_FRONT_BIAS)
        dotr_mesh_span_depth(&span,formats[((dotr_mesh_t *)p)->layout].count,
                             order==DOTR_ORDER_FRONT ? 0xffffff : 0xfffff8);
    unsigned key=order==DOTR_ORDER_LAST ? DOTR_EFFECT_LAST_OT_KEY :
                 order==DOTR_ORDER_DEPTH ? (unsigned)mean : 0;
    scene_emit(p,key,span.v);
    if(twice) scene_emit(p,key,span.v);
}

void dotr_c_scene_submit(const dotr_mesh_span_t *span,const void *p,unsigned key) {
    scene_emit(p,key,span->v);
}

void dotr_b_mesh_submit(const dotr_mesh_span_t *span,const void *p,unsigned key) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    scene_emit(p,key,span->v);
}

/* Reuse immutable view-space corners, including the authored half-pixel
 * offset for a sample of the previous display. No per-frame XYZ packet. */
void dotr_b_mesh_cover(const void *attributes) {
    static const dotr_mesh_span_t wide={.v={
        {1536,1792,0x1.fffffep-1f},{2560,1792,0x1.fffffep-1f},
        {1536,2304,0x1.fffffep-1f},{2560,2304,0x1.fffffep-1f}}};
    static const dotr_mesh_span_t display={.v={
        {1727.5f,1823.5f,0x1.fffffep-1f},{2367.5f,2271.5f,0x1.fffffep-1f}}};
    const dotr_mesh_t *m=attributes;
    /* B000 covers the display. Use the previous frame directly so the
     * attack can run without allocating a second full-size history surface. */
    if(scene.recipe && scene.recipe->id==0 && m->surface==DOTR_MESH_DISPLAY && m->blend==DOTR_MESH_OVER) {
        const unsigned char *rgba=(const unsigned char *)attributes+16;
        dotr_b_previous_frame((unsigned char[]){rgba[2],rgba[1],rgba[0],rgba[3]});
        return;
    }
    dotr_b_mesh_submit(m->layout==DOTR_MESH_FLAT ? &wide : &display,attributes,0);
}

void dotr_b_mesh_gradient(const void *top,const void *bottom,unsigned blend,unsigned key) {
    static const dotr_mesh_span_t full={.v={
        {1728,1808,0x1.fffffep-1f},{2368,1808,0x1.fffffep-1f},
        {1728,2288,0x1.fffffep-1f},{2368,2288,0x1.fffffep-1f}}};
    struct {
        dotr_mesh_t material;
        struct { unsigned char color[4],pad[12]; } v[4];
    } attr;
    dotr_mesh_begin(&attr,DOTR_MESH_COLOR);
    dotr_mesh_blend(&attr,blend);
    for(unsigned i=0;i<4;i++) dotr_mesh_color(attr.v[i].color,i<2 ? top : bottom);
    dotr_b_mesh_submit(&full,&attr,key);
}

void dotr_b_mesh_feedback(void *attributes,const int *x,const int *y,unsigned key) {
    /* Unshifted, uniformly tinted display quads need no copy. Retain
     * the textured path for distortion, gradients and other blends. */
    const dotr_mesh_t *m=attributes;
    const uint8_t *rgba=(const uint8_t *)attributes+16;
    if(scene.recipe && !scene.history_color && m->layout==DOTR_MESH_LIT &&
       m->surface==DOTR_MESH_DISPLAY && m->blend==DOTR_MESH_OVER && !key) {
        bool plain=true;
        for(unsigned i=0;i<4;++i)
            if(x[i] || y[i] || memcmp(rgba,rgba+24*i,4)) plain=false;
        if(plain) {
            dotr_b_previous_frame((unsigned char[]){rgba[2],rgba[1],rgba[0],rgba[3]});
            return;
        }
    }
    dotr_mesh_span_t span;
    for(unsigned i=0;i<4;i++) {
        float uv[2]={i&1 ? 640.f/1024 : 0.f, i&2 ? 448.f/512 : 0.f};
        __builtin_memcpy((uint8_t *)attributes+24+24*i,uv,sizeof uv);
        span.v[i][0]=(i&1 ? 2368.f : 1728.f)+x[i];
        span.v[i][1]=(i&2 ? 2272.f : 1824.f)+y[i];
        span.v[i][2]=0x1.fffffep-1f;
    }
    dotr_b_mesh_submit(&span,attributes,key);
}

#include <sh4zam/shz_trig.h>

/* Independent of the material stride: no packet XYZ stores or readback. */
static inline void effect_xy(float p[4],float x,float y,float q) {
    p[0]=x; p[1]=y; p[2]=q;
}

/* Each edge belongs to two adjacent primitives. Keep reciprocal depth
 * separate from the ordering key, even when drawing in front. */
static inline bool effect_corner(float out[4],const float v[4],unsigned flags) {
    screen_point_t point=project_view(v);
    if(!point.q) return false;
    effect_xy(out,point.x,point.y,flags&(1u<<19) ? 0x1.fffffep-1f : point.q);
    out[3]=v[3];
    return true;
}

void dotr_c_scene_spot(const void *view,void *p,float radius,float z,int count,unsigned flags) {
    if(count<=0) return;
    dotr_mesh_span_t s;
    _Alignas(16) float point[4]={0,0,z,1},v[4];
    dotr_geom_transform_points(v,view,point,1);
    if(!effect_corner(s.v[0],v,flags)) return;
    float step=6.2831855f/count;
    bool left=false;
    for(int i=0;i<=count;i++) {
        /* FSCA approximates the interior angles; seal the seam at (r,0). */
        shz_sincos_t sc=shz_sincosf(i==count ? 0.f : step*i);
        point[0]=radius*sc.cos;
        point[1]=radius*sc.sin;
        dotr_geom_transform_points(v,view,point,1);
        bool right=effect_corner(s.v[2],v,flags);
        if(left && right) {
            unsigned key=flags&(1u<<19) ? 0 : flags&(1u<<18) ? DOTR_EFFECT_LAST_OT_KEY :
                         (unsigned)((s.v[0][3]+s.v[1][3]+s.v[2][3])/3.f);
            scene_emit(p,key,s.v);
            if(flags&(1u<<28)) scene_emit(p,key,s.v);
        }
        if(right) __builtin_memcpy(s.v[1],s.v[2],sizeof s.v[1]);
        left=right;
    }
}

void dotr_b_mesh_spot(const void *view,void *p,float radius,float z,int count,unsigned flags) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    dotr_c_scene_spot(view,p,radius,z,count,flags);
}

static bool annulus_edge(float edge[2][4],const void *view,const void *a,const void *b,unsigned flags) {
    _Alignas(16) float xyz[2][4],v[2][4];
    dotr_mesh_sample(xyz[0],a);
    dotr_mesh_sample(xyz[1],b);
    dotr_geom_transform_points(v,view,xyz,2);
    return effect_corner(edge[0],v[0],flags) && effect_corner(edge[1],v[1],flags);
}

void dotr_c_scene_annulus(const void *view,void *p,const void *a,const void *b,
                          const void *inner,const void *outer,unsigned flags) {
    dotr_mesh_span_t s;
    float first[2][4];
    bool start=annulus_edge(first,view,a,b,flags),left=start;
    if(start) __builtin_memcpy(s.v,first,sizeof first);
    ((dotr_mesh_t *)p)->perspective=1;
    for(unsigned i=0;i<30;i++) {
        bool right;
        if(i<29) {
            right=annulus_edge(s.v+2,view,(const uint8_t *)inner+i*16,
                               (const uint8_t *)outer+i*16,flags);
        } else {
            right=start;
            if(start) __builtin_memcpy(s.v+2,first,sizeof first);
        }
        if(left && right) {
            unsigned key=flags&(1u<<19) ? 0 :
                (unsigned)((s.v[0][3]+s.v[1][3]+s.v[2][3]+s.v[3][3])*.25f);
            scene_emit(p,key,s.v);
        }
        if(right) __builtin_memcpy(s.v,s.v+2,sizeof first);
        left=right;
    }
}

void dotr_b_mesh_annulus(const void *view,void *p,const void *a,const void *b,
                         const void *inner,const void *outer,unsigned flags) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    dotr_c_scene_annulus(view,p,a,b,inner,outer,flags);
}

void dotr_b_mesh_halo(const dotr_mesh_center_t *c,float radius,float width,
                      unsigned quarters,unsigned flags,const void *fan,const void *rim) {
    /* The controller caps subdivisions at nine per quadrant. One FSCA
     * pair per shared rim point, with the last point exactly at turn zero. */
    if(!quarters) return;
    unsigned n=4*quarters, key=flags&128 ? 0 : (unsigned)c->w;
    unsigned step=(1u<<28)/n;
    float q=flags&128 ? 0x1.fffffcp-1f : c->q;
    float x=c->x+radius,y=c->y;
    dotr_mesh_span_t s;
    for(unsigned i=1;i<=n;i++) {
        float ax=x,ay=y;
        shz_sincos_t sc=shz_sincosu16((uint16_t)((step*i+2048)>>12));
        x=c->x+sc.cos*radius;
        y=c->y+sc.sin*radius;
        effect_xy(s.v[0],c->x,c->y,q);
        effect_xy(s.v[1],ax,ay,q);
        effect_xy(s.v[2],x,y,q);
        dotr_b_mesh_submit(&s,fan,key);
        if(flags&1) continue;
        effect_xy(s.v[0],ax,ay-width,q);
        effect_xy(s.v[1],x,y-width,q);
        effect_xy(s.v[2],ax,ay+width,q);
        effect_xy(s.v[3],x,y+width,q);
        dotr_b_mesh_submit(&s,rim,key);
        effect_xy(s.v[0],ax+width,ay,q);
        effect_xy(s.v[1],x+width,y,q);
        effect_xy(s.v[2],ax-width,ay,q);
        effect_xy(s.v[3],x-width,y,q);
        dotr_b_mesh_submit(&s,rim,key);
    }
}

/* Spline station: midpoint and two independent edges. Reuse the projected
 * right station as the next left, including when only one side was visible. */
void dotr_b_mesh_sword(dotr_mesh_span_t *station,const dotr_mesh_span_t *previous,
                       const void *points,const void *view,const void *p) {
    _Alignas(16) float projected[3][4];
    dotr_geom_transform_points(projected,view,points,3);
    for(unsigned i=0;i<3;i++)
        if(!effect_corner(station->v[i],projected[i],0)) station->v[i][2]=0;
    if(!previous || !previous->v[0][2] || !station->v[0][2]) return;
    dotr_mesh_span_t strip;
    __builtin_memcpy(strip.v[0],previous->v[0],16);
    __builtin_memcpy(strip.v[1],station->v[0],16);
    for(unsigned i=1;i<3;i++) {
        if(!previous->v[i][2] || !station->v[i][2]) continue;
        __builtin_memcpy(strip.v[2],previous->v[i],16);
        __builtin_memcpy(strip.v[3],station->v[i],16);
        dotr_b_mesh_submit(&strip,p,0);
    }
}

/* Four sectors share a center. Types 1/5 share all four even corners;
 * 2/6 intentionally use the unshifted even point on the trailing edge. */
void dotr_c_scene_outline(const void *center,const void *ring,const void *view,
                         unsigned type,float size,unsigned flags,void *p) {
    const unsigned char *r=ring;
    if(type==3) {
        const float x[4]={-size,size,-size,size},y[4]={size,size,-size,-size};
        for(unsigned i=0;i<8;i++) {
            float pos[4];
            dotr_mesh_sample(pos,r+i*16);
            dotr_mesh_face(p,view,x,y,pos[0],pos[1],pos[2],((dotr_mesh_t *)p)->surface,
                           flags&~1u,NULL);
        }
        return;
    }
    bool shared=type==1 || type==5;
    if(!shared && type!=2 && type!=6) return;
    _Alignas(16) float corners[12][4];
    dotr_mesh_sample(corners[8],center);
    for(unsigned i=0;i<8;i++) {
        dotr_mesh_sample(corners[i],r+i*16);
        if(!shared && !(i&1) && i) dotr_mesh_sample(corners[8+i/2],corners[i]);
        if(shared || i)
            for(unsigned k=0;k<3;k++) corners[i][k]+=corners[8][k];
    }
    unsigned n=shared ? 9 : 12;
    dotr_geom_transform_points(corners,view,corners,n);
    for(unsigned i=0;i<n;i++)
        if(!effect_corner(corners[i],corners[i],flags)) corners[i][2]=0;
    if(!corners[8][2]) return;
    dotr_mesh_span_t s;
    for(unsigned i=0;i<4;i++) {
        unsigned a=2*i+1,b=shared ? (i<2 ? 2 : 6) : (a+1)&7;
        unsigned c=shared ? (i==1 || i==2 ? 4 : 0) : (i ? 8+i : 0);
        if(!corners[a][2] || !corners[b][2] || !corners[c][2]) continue;
        __builtin_memcpy(s.v[0],corners[a],16);
        __builtin_memcpy(s.v[1],corners[b],16);
        __builtin_memcpy(s.v[2],corners[c],16);
        __builtin_memcpy(s.v[3],corners[8],16);
        float w=s.v[0][3]+s.v[1][3]+s.v[2][3]+s.v[3][3];
        dotr_c_scene_submit(&s,p,flags&(1u<<19) ? 0 : (unsigned)(w*.25f));
    }
}

void dotr_b_mesh_outline(const void *center,const void *ring,const void *view,
                         unsigned type,float size,unsigned flags,void *p) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    dotr_c_scene_outline(center,ring,view,type,size,flags,p);
}

/* The laser tests the displaced endpoints, not the center line. */
int dotr_b_mesh_endpoint(const void *xyz,const void *view,dotr_mesh_center_t *out) {
    _Alignas(16) float v[4];
    dotr_geom_transform_points(v,view,xyz,1);
    screen_point_t pos=project_view(v);
    if(!pos.q) return 0;
    *out=(dotr_mesh_center_t){pos.x,pos.y,pos.q,v[3]};
    return 1;
}

void dotr_b_mesh_laser(const dotr_mesh_center_t edge[2],float w0,float w1,unsigned flags,const void *p) {
    dotr_mesh_span_t s;
    bool front=flags&(1u<<19);
    unsigned key=front ? 0 : (unsigned)((edge[0].w+edge[1].w)*.5f);
    for(unsigned i=0;i<2;i++)
        effect_xy(s.v[2+i],edge[i].x,edge[i].y,front ? 0x1.fffffep-1f : edge[i].q);
    for(unsigned j=0;j<4;j++) {
        unsigned axis=j<2;
        for(unsigned i=0;i<2;i++) {
            effect_xy(s.v[i],edge[i].x,edge[i].y,s.v[2+i][2]);
            float width=i ? w1 : w0;
            s.v[i][axis]+=j&1 ? -width : width;
        }
        if(in_particle_window(s.v[0][0],s.v[0][1]) && in_particle_window(s.v[1][0],s.v[1][1]))
            dotr_b_mesh_submit(&s,p,key);
    }
}

void dotr_b_mesh_ribbon(const void *points,const void *view,void *p) {
    dotr_mesh_span_t s;
    if(!dotr_mesh_prepare(&s,points,view,p,NULL)) return;
    for(unsigned i=0;i<4;i++)
        if(!in_particle_window(s.v[i][0],s.v[i][1])) return;
    dotr_b_mesh_submit(&s,p,0);
}

void dotr_b_mesh_cross(const dotr_mesh_center_t edge[2],float h0,float h1,const void *p) {
    dotr_mesh_span_t s;
    for(unsigned axis=0;axis<2;axis++) {
        for(unsigned i=0;i<2;i++) {
            const dotr_mesh_center_t *c=edge+i;
            float h=i ? h1 : h0;
            effect_xy(s.v[2*i],c->x-(axis ? h : 0),c->y+(axis ? 0 : h),c->q);
            effect_xy(s.v[2*i+1],c->x+(axis ? h : 0),c->y-(axis ? 0 : h),c->q);
        }
        dotr_b_mesh_submit(&s,p,0);
    }
}

void dotr_b_mesh_square(const dotr_mesh_center_t *c,float r,unsigned flags,const void *p) {
    /* Preserve the strip winding. Turn the positions, not the atlas UVs. */
    static const uint8_t turn[4][4]={{0,1,2,3},{2,0,3,1},{3,2,1,0},{1,3,0,2}};
    const uint8_t *order=turn[(flags>>4)&3];
    dotr_mesh_span_t s;
    float q=flags&128 ? 0x1.fffffcp-1f : c->q;
    for(unsigned i=0;i<4;i++) {
        unsigned j=order[i];
        effect_xy(s.v[i],c->x+(j&1 ? r : -r),c->y+(j&2 ? r : -r),q);
    }
    dotr_b_mesh_submit(&s,p,flags&128 ? 0 : (unsigned)c->w);
}

void dotr_b_mesh_trail(const dotr_mesh_center_t edge[2],float start,float end,const void *p) {
    dotr_mesh_span_t s;
    unsigned axis=shz_fabsf(edge[1].x-edge[0].x)>shz_fabsf(edge[1].y-edge[0].y);
    for(unsigned i=0;i<2;i++) {
        const dotr_mesh_center_t *e=edge+i;
        float h=i ? end : start;
        effect_xy(s.v[2*i],e->x,e->y,e->q);
        effect_xy(s.v[2*i+1],e->x,e->y,e->q);
        s.v[2*i][axis]-=h;
        s.v[2*i+1][axis]+=h;
    }
    dotr_b_mesh_submit(&s,p,(unsigned)edge->w);
}

void dotr_b_mesh_beam(const dotr_mesh_center_t edge[2],float width,float length,unsigned flags,const void *p) {
    dotr_mesh_span_t s;
    float dx=edge[1].x-edge[0].x,dy=edge[1].y-edge[0].y;
    float w=shz_sqrtf(dx*dx+dy*dy)*width/length;
    unsigned axis=shz_fabsf(dx)>shz_fabsf(dy);
    /* This beam stays on the first point's depth plane, unlike a trail. */
    float q=flags&(1u<<19) ? 0x1.fffffep-1f : edge->q;
    for(unsigned i=0;i<2;i++) {
        effect_xy(s.v[i],edge[i].x,edge[i].y,q);
        effect_xy(s.v[i+2],edge[i].x,edge[i].y,q);
        s.v[i][axis]-=w;
        s.v[i+2][axis]+=w;
    }
    dotr_b_mesh_submit(&s,p,flags&(1u<<19) ? 0 : (unsigned)((edge[0].w+edge[1].w)*.5f));
}

void dotr_b_mesh_bolt(const dotr_mesh_center_t edge[2],float scale,unsigned turn,unsigned flags,const void *p) {
    static const unsigned char flip[]={0,3,1,2};
    float dx=edge[1].x-edge[0].x,dy=edge[1].y-edge[0].y;
    float w=shz_sqrtf(dx*dx+dy*dy)*scale;
    unsigned axis=shz_fabsf(dx)>shz_fabsf(dy);
    unsigned key=flags&128 ? 0 : (unsigned)(edge[0].w<edge[1].w ? edge[0].w : edge[1].w);
    dotr_mesh_span_t s;
    for(unsigned i=0;i<4;i++) {
        unsigned j=i^flip[turn&3];
        const dotr_mesh_center_t *c=edge+(j&1);
        effect_xy(s.v[i],c->x,c->y,flags&128 ? 0x1.fffffcp-1f : edge[j>>1].q);
        s.v[i][axis]+=j&2 ? w : -w;
    }
    dotr_b_mesh_submit(&s,p,key);
}

void dotr_b_mesh_star(const dotr_mesh_center_t *c,float length,float width,float angle,unsigned flags,const void *p) {
    /* The other ray is exactly half a turn away. One approximate FSCA
     * pair gives both tips and the common width axis. */
    shz_sincos_t sc=shz_sincosf_deg(angle);
    unsigned axis=shz_fabsf(sc.cos)>shz_fabsf(sc.sin);
    float q=flags&128 ? 0x1.fffffcp-1f : c->q;
    unsigned key=flags&128 ? 0 : (unsigned)c->w;
    dotr_mesh_span_t s;
    for(unsigned i=0;i<2;i++,length=-length) {
        effect_xy(s.v[2],c->x+length*sc.cos,c->y+length*sc.sin,q);
        effect_xy(s.v[3],c->x,c->y,q);
        for(unsigned j=0;j<2;j++) {
            effect_xy(s.v[0],s.v[2][0],s.v[2][1],q);
            effect_xy(s.v[1],c->x,c->y,q);
            s.v[0][axis]+=j ? width : -width;
            s.v[1][axis]+=j ? width : -width;
            dotr_b_mesh_submit(&s,p,key);
        }
    }
}

void dotr_b_mesh_ray(const dotr_mesh_center_t edge[2],float w,unsigned flags,const void *p) {
    const dotr_mesh_center_t *a=edge,*b=edge+1;
    float q=flags&128 ? 0x1.fffffcp-1f : a->q;
    float end=flags&128 ? q : b->q;
    unsigned key=flags&128 ? 0 : (unsigned)(a->w<b->w ? a->w : b->w);
    dotr_mesh_span_t s;
    if(shz_fabsf(b->x-a->x)>shz_fabsf(b->y-a->y)) {
        effect_xy(s.v[0],a->x+(a->x<b->x ? -w : w),a->y,q);
        effect_xy(s.v[1],a->x,a->y-w,q);
        effect_xy(s.v[2],a->x,a->y+w,end);
    } else {
        effect_xy(s.v[0],a->x,a->y+(a->y<b->y ? -w : w),q);
        effect_xy(s.v[1],a->x-w,a->y,q);
        effect_xy(s.v[2],a->x+w,a->y,end);
    }
    effect_xy(s.v[3],b->x,b->y,end);
    dotr_b_mesh_submit(&s,p,key);
}

void dotr_b_mesh_billboard(const dotr_mesh_center_t *c,float hx,float hy,
                           unsigned flags,const void *p) {
    dotr_mesh_span_t s;
    float q=flags&(1u<<19) ? 0x1.fffffep-1f : c->q;
    effect_xy(s.v[0],c->x-hx,c->y-hy,q);
    effect_xy(s.v[1],c->x+hx,c->y-hy,q);
    effect_xy(s.v[2],c->x-hx,c->y+hy,q);
    effect_xy(s.v[3],c->x+hx,c->y+hy,q);
    dotr_b_mesh_submit(&s,p,flags&(1u<<19) ? 0 : (unsigned)c->w);
}

static void fade_band(float top,float bottom,unsigned a,unsigned b) {
    struct {
        dotr_mesh_t material;
        struct { uint8_t rgba[4]; float pad[3]; } v[4];
    } attr={.material={.layout=DOTR_MESH_COLOR,.blend=DOTR_MESH_ADD}};
    dotr_mesh_span_t span;
    for(unsigned i=0;i<4;i++) {
        memset(attr.v[i].rgba,255,3);
        attr.v[i].rgba[3]=i<2 ? a : b;
        span.v[i][0]=i&1 ? 2368.f : 1728.f;
        span.v[i][1]=i<2 ? top : bottom;
        span.v[i][2]=0x1.fffffep-1f;
    }
    dotr_b_mesh_submit(&span,&attr,0);
}

/* Both script variants use this five-byte timer. Sample the ramp before
 * reversing direction, then use the updated flags for the visible band. */
void dotr_b_mesh_fade(unsigned char *timer) {
    unsigned cur=timer[0], duration=timer[2], mode=timer[4];
    unsigned alpha=128;
    if((mode&7)==1) alpha=(unsigned)(128.f/duration*cur);
    if((mode&7)==2) alpha=((duration-cur)<<7)/duration;
    if(cur==1 && (mode&128)) {
        timer[0]=cur=duration;
        timer[4]=mode=mode&1 ? 2 : 1;
    }
    if(mode&8) alpha>>=1;
    if(mode&16) {
        unsigned half=duration>>1, age=duration-cur;
        unsigned edge=age>half ? (128/half)*(age>>1) : 0;
        float extent=(448.f/half)*(age>half ? half : age);
        fade_band(2048.f-extent,2048.f,edge,128);
        fade_band(2048.f,2048.f+extent,128,edge);
    } else fade_band(1824.f,2272.f,mode&64 ? 0 : alpha,mode&32 ? 0 : alpha);
}

void dotr_mesh_paint(void *points,void *p,const void *matrix,int group) {
    (void)group;
    dotr_c_scene_draw(points,matrix,p,NULL,DOTR_ORDER_DEPTH);
}

void dotr_b_mesh_draw(void *points,const void *matrix,void *p,float *depth,enum dotr_mesh_order order) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    dotr_c_scene_draw(points,matrix,p,depth,order);
}

/* Trail sections are contiguous, not depth-sorted internally. Undo the
 * orderer's newest-first tie rule on this span only. Keep material tags
 * with their vertices, including when a rejected section leaves a gap. */
unsigned dotr_b_mesh_group_begin(void) {
    return pool.count;
}
void dotr_b_mesh_group_end(unsigned first) {
    if(pool.error) return;
    if(!pool.out || !scene.recipe || first>pool.count) {
        pool.error=-EINVAL;
        return;
    }
    if(pool.count-first<2) return;
    /* Reverse indices, not 128-byte quads. Overlapping inner groups
     * compose in the same order as the former physical reversals. */
    orbit_quad_t *q=(void *)pool.packets;
    for(unsigned i=scene.indexed;i<pool.count;++i) q[i].v[3].oargb=i;
    scene.indexed=pool.count;
    for(unsigned end=pool.count-1;first<end;++first,--end) {
        unsigned tmp=q[first].v[3].oargb;
        q[first].v[3].oargb=q[end].v[3].oargb;
        q[end].v[3].oargb=tmp;
    }
}

void dotr_b_mesh_group_at(unsigned first,unsigned depth) {
    dotr_b_mesh_group_end(first);
    if(pool.error) return;
    orbit_quad_t *q=(void *)pool.packets;
    for(unsigned i=first;i<pool.count;++i)
        q[i<scene.indexed ? q[i].v[3].oargb : i].v[0].oargb=
            depth>DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : depth;
}

void dotr_b_mesh_group_back(unsigned first) {
    dotr_b_mesh_group_at(first,DOTR_EFFECT_LAST_OT_KEY);
}

static int finish_c_scene(dotr_field_packet_buffer_t *out,int invocation) {
    dotr_duel_effect_cards_t *cards=scene.cards;
    scene.cards=NULL;
    int rc=invocation ? invocation : pool.error;
    if(!rc && (uint8_t *)out->packets+out->bytes!=(uint8_t *)pool.packets) rc=-ESTALE;
    if(!rc && scene.strip_bytes) out->bytes+=scene.strip_bytes;
    else if(!rc && pool.count) {
        const pvr_poly_hdr_t *headers[C_MATERIALS];
        for(unsigned i=0;i<scene.material_count;++i) headers[i]=&scene.headers[i];
        rc=effect_quad_finish_indexed(out,pool.packets,pool.count,headers,scene.indexed);
    }
    if(rc && cards) {
        cards->count=0;
        cards->fragments=false;
    }
    return rc;
}
