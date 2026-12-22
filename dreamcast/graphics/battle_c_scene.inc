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
    unsigned prepared,ready,progress,material_count;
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
             actor_crop.width>s->width || actor_crop.height>s->height)) {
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
    if(pool.error || !actor_crop.image || end==first) return;
    if(!actor_crop.post || !actor_crop.post_bytes || *actor_crop.post_bytes || end<first ||
       (uintptr_t)actor_crop.post%32 || (end-first)>actor_crop.post_capacity/(sizeof(pvr_poly_hdr_t)+sizeof(orbit_quad_t))) {
        pool.error=-ENOSPC;
        return;
    }
    uint8_t *out=actor_crop.post;
    for(unsigned i=first;i<end;++i) {
        orbit_quad_t q=((orbit_quad_t *)pool.packets)[i];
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
            q.v[j].x-=actor_crop.x;
            q.v[j].y-=actor_crop.y;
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
        ripple_point_t p[4];
        unsigned i=0;
        for(;i<4;++i) {
            p[i]=ripple_project(v[i]);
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
                .x=p[i].x/16.f-pool.x,.y=p[i].y/16.f-pool.y,.z=p[i].q,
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
    ripple_point_t top[2]={{0}};
    for(int r=0;r<=23;++r) {
        float x=grid[r][0][0],y=grid[r][0][1];
        _Alignas(16) float src[2][4]={{x-128,y,0,1},{x+128,y,0,1}},v[2][4];
        dotr_geom_transform_points(v,matrix,src,2);
        ripple_point_t lower[]={ripple_project(v[0]),ripple_project(v[1])};
        if(top[0].q && top[1].q && lower[0].q && lower[1].q) {
            if(bytes+DOTR_EFFECT_QUAD_BYTES>available) {
                pool.error=-ENOSPC;
                return;
            }
            pvr_vertex_t *p=(void *)((uint8_t *)pool.packets+bytes);
            for(unsigned i=0;i<4;++i) {
                ripple_point_t a=(i<2 ? top : lower)[i&1];
                p[i]=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=a.x/16.f-pool.x,.y=a.y/16.f-pool.y,.z=0xffffff*0x1p-24f,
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
    ripple_point_t p[8];
    for(unsigned i=0;i<4;++i) {
        for(unsigned j=0;j<3;++j) {
            float x=inner[i][j];
            src[i][j]=x+x/6.f;
            src[i+4][j]=x;
        }
    }
    dotr_geom_transform_points(v,matrix,src,8);
    for(unsigned i=0;i<8;++i) p[i]=ripple_project(v[i]);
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
            ripple_point_t q=p[((k-(i&1))&3)+(i>=2 ? 4 : 0)];
            *dst++=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=q.x/16.f-pool.x,.y=q.y/16.f-pool.y,.z=0xffffff*0x1p-24f,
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
int dotr_b_mesh_point(const void *xyz,const void *matrix,void *out,float *depth) {
    _Alignas(16) float view[16],v[4];
    if(!matrix) {
        RhView_GetWorldScreenMatrix(view);
        matrix=view;
    }
    dotr_geom_transform_points(v,matrix,xyz,1);
    float inv=1.f/v[3],x=v[0]*inv,y=v[1]*inv,z=v[2]*inv;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)) return 0;
    dotr_store_projected_xyz(out,(uint16_t)(x*16),(uint16_t)(y*16),(uint32_t)z);
    if(depth) *depth=v[3];
    return 1;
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
void dotr_b_mesh_wave(void *p,const void *rect,unsigned mask,unsigned span,const float *depth) {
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
        float q=1.f/depth[i];
        float uvq[3]={q,(i&1 ? (int)span*(1.f/16) : 0.f)*q,
                      (i<2 ? sides[2]+.5f : sides[3]-.5f)*(1.f/128)*q};
        memcpy((uint8_t *)p+20+i*24,uvq,sizeof uvq);
    }
}

/* These scene triggers only consume the accepted W, never a screen vertex. */
void dotr_b_mesh_depth(const void *point,float *depth) {
    _Alignas(16) float view[16],v[4];
    RhView_GetWorldScreenMatrix(view);
    dotr_geom_transform_points(v,view,point,1);
    float inv=1.f/v[3],x=v[0]*inv,y=v[1]*inv,z=v[2]*inv;
    if(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215)
        *depth=v[3];
}

int dotr_mesh_project(void *points,const void *matrix,void *p,float *depth) {
    dotr_mesh_t *m=p;
    if(!m || !points || !m->layout || m->layout>=DOTR_MESH_LIMIT) {
        pool.error=-EINVAL;
        return 0;
    }
    _Alignas(16) float view[16],v[4][4];
    if(!matrix) {
        RhView_GetWorldScreenMatrix(view);
        matrix=view;
    }
    const mesh_format_t *fmt=&formats[m->layout];
    float (*src)[4]=points;
    for(unsigned i=0;i<fmt->count;++i) src[i][3]=1.f;
    dotr_geom_transform_points(v,matrix,src,fmt->count);
    float sum=0;
    for(unsigned i=0;i<fmt->count;++i) {
        ripple_point_t clip=ripple_project(v[i]);
        if(!clip.q) return 0;
        uint8_t *dst=(uint8_t *)p+fmt->first+fmt->stride*i;
        if(!((uintptr_t)dst&3)) {
            uint32_t q;
            __builtin_memcpy(&q,&clip.q,4);
            ((mesh_word_t *)dst)[0]=clip.x|((uint32_t)clip.y<<16);
            ((mesh_word_t *)dst)[1]=q;
        } else memcpy(dst,&clip,8);
        sum+=v[i][3];
    }
    m->perspective=1;
    if(depth) *depth=sum/fmt->count;
    return 1;
}

int dotr_b_mesh_corners(const void *a,const void *b,const void *c,const void *d,const void *matrix,void *p,float *depth) {
    const dotr_mesh_t *m=p;
    if(!m || !m->layout || m->layout>=DOTR_MESH_LIMIT ||
       formats[m->layout].count!=(d ? 4 : 3)) {
        pool.error=-EINVAL;
        return 0;
    }
    _Alignas(16) float points[4][4];
    memcpy(points[0],a,12);
    memcpy(points[1],b,12);
    memcpy(points[2],c,12);
    if(d) memcpy(points[3],d,12);
    return dotr_mesh_project(points,matrix,p,depth);
}

void dotr_mesh_paint(void *points,void *p,const void *matrix,int group) {
    (void)group;
    float depth;
    if(dotr_mesh_project(points,matrix,p,&depth)) dotr_c_scene_emit(p,(unsigned)depth);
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
    uint32_t uv=mesh_word(st);
    float x=(uv&16383)/16.f,y=((uv>>16)&16383)/16.f;
    if(m->crop) {
        x=mesh_limit(x,m->bounds[0]+.5f,m->bounds[0]+m->bounds[2]-.5f);
        y=mesh_limit(y,m->bounds[1]+.5f,m->bounds[1]+m->bounds[3]-.5f);
    }
    v->u=x*view->du;
    v->v=y*view->dv;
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
        if(!isfinite(rect[i])) {
            pool.error=-EINVAL;
            return;
        }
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
        if(v[i].z!=z || !isfinite(a[i].u) || !isfinite(a[i].v)) {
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
    const float du=1.f/(int)actor_crop.image->width,dv=1.f/(int)actor_crop.image->height;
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
                .u=mesh_limit(p->u,.5f,(int)actor_crop.width-.5f)*du,
                .v=mesh_limit(p->v,.5f,(int)actor_crop.height-.5f)*dv,.argb=p->color};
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
                          float start,float extent,float scale) {
    float lo=*s-start,hi=*t-start;
    if(!isfinite(lo) || !isfinite(hi) || (lo<0 && hi<0) || (lo>extent && hi>extent))
        return false;
    float u=mesh_limit(lo,0,extent),v=mesh_limit(hi,0,extent);
    if(u!=lo || v!=hi) {
        float slope=(*b-*a)/(hi-lo);
        *a+=(u-lo)*slope;
        *b+=(v-hi)*slope;
    }
    *s=mesh_limit(u,.5f,extent-.5f)*scale;
    *t=mesh_limit(v,.5f,extent-.5f)*scale;
    return *a!=*b;
}

static bool shot_sprite(pvr_vertex_t *v) {
    const dotr_battle_crop_t *c=&actor_crop;
    v[0].u*=1024; v[1].u*=1024;
    v[0].v*=512; v[1].v*=512;
    return shot_interval(&v[0].x,&v[1].x,&v[0].u,&v[1].u,
                         c->x,(int)c->width,1.f/(int)c->image->width) &&
           shot_interval(&v[0].y,&v[1].y,&v[0].v,&v[1].v,
                         c->y-16,(int)c->height,1.f/(int)c->image->height);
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

void dotr_c_scene_emit(const void *vertices,unsigned key) {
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
    for(unsigned i=0;i<fmt->count;++i) {
        const uint8_t *point=bytes+fmt->first+i*fmt->stride;
        uint32_t xy=mesh_word(point),packed=mesh_word(point+4);
        float z=(packed&0xffffff)*0x1p-24f;
        /* Some B bodies override only the low 24 bits after projection.
         * The remaining byte belongs to the old q, not a new float. */
        if(m->perspective && (packed&0xffffff)!=0xffffff &&
           !(scene.recipe && (packed&0xffffff)==0xfffff8)) z=mesh_float(packed);
        if(!(z>0.f) || !isfinite(z)) return;
        dst[i]=(pvr_vertex_t){.flags=PVR_CMD_VERTEX,.x=(xy&65535)/16.f-pool.x,.y=(xy>>16)/16.f-pool.y,.z=z,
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
    /* 12.4 screen coordinates: the smallest nonzero doubled area is
     * 1/256 pixel². A collapsed first triangle need not collapse the strip. */
    if(!sh4der_tri_area_px_ok(dst[0].x,dst[0].y,dst[1].x,dst[1].y,dst[2].x,dst[2].y,1.f/256) &&
       !sh4der_tri_area_px_ok(dst[1].x,dst[1].y,dst[2].x,dst[2].y,dst[3].x,dst[3].y,1.f/256)) return;
    dst[3].flags=PVR_CMD_VERTEX_EOL;
    dst[0].oargb=key>DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : key;
    dst[1].oargb=material;
    ++pool.count;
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
    orbit_quad_t *q=(void *)pool.packets;
    for(unsigned end=pool.count;first<end && first<--end;++first)
        dotr_quad_swap(q+first,q+end);
}

void dotr_b_mesh_group_at(unsigned first,unsigned depth) {
    dotr_b_mesh_group_end(first);
    if(pool.error) return;
    orbit_quad_t *q=(void *)pool.packets;
    for(unsigned i=first;i<pool.count;++i)
        q[i].v[0].oargb=depth>DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : depth;
}

void dotr_b_mesh_group_back(unsigned first) {
    dotr_b_mesh_group_at(first,DOTR_EFFECT_LAST_OT_KEY);
}

void dotr_b_mesh_emit(const void *vertices,unsigned key) {
    if(!scene.recipe || pool.weather!=((1u<<16)|scene.recipe->id)) {
        pool.error=-ESTALE;
        return;
    }
    dotr_c_scene_emit(vertices,key);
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
        rc=effect_quad_finish(out,pool.packets,pool.count,headers);
    }
    if(rc && cards) {
        cards->count=0;
        cards->fragments=false;
    }
    return rc;
}
