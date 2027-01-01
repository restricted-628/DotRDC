#include "battle_pool.h"
#include "dreamcast/file_disc.h"
#include "dreamcast/fp32.h"
#include "ready_texture_read.h"
#include "practice_effect_order.h"
#include "effect_packet_move.h"
#include "dreamcast/battle_jitter.h"
#include "dreamcast/campaign_effect_draw.h"
#include "dreamcast/geom_transform.h"
#include <sh4der/sh4der_guard.h>
#include <sh4zam/shz_scalar.h>
#include <math.h>

/* B515 alternates 3/4 spawns per tick for each of two populations.
 * Budget 64 single-sample ticks plus 22 six-sample ticks with margin.
 * Only sort metadata lives here; vertex space is checked per frame. */
enum { SPRITE_LIMIT = 500, LIMIT = 704 };
static const dotr_model_extent_t cells = {0, 16384, 16384, {
    0x44,0xd8,0x9d,0x01,0x21,0x74,0xbf,0xc5,0x47,0x24,0xc2,0x89,0xb1,0xd7,0x87,0xfb,
    0x74,0xa6,0xa8,0x21,0xd2,0xdb,0xec,0xd4,0x41,0xbc,0x24,0xce,0xeb,0xc0,0x27,0x1d
}};
static const dotr_model_extent_t dark_cells = {0, 16384, 16384, {
    0x34,0xe2,0x05,0x75,0xdd,0xcc,0x2d,0xc4,0x37,0x18,0x4b,0x3a,0x60,0x27,0xaa,0x62,
    0x51,0x8e,0xf9,0x47,0xd3,0x7d,0x42,0x4d,0x2d,0xe9,0xb9,0xee,0xe0,0xac,0xae,0x42
}};
static const dotr_model_extent_t smoke_cells = {0, 32768, 32768, {
    0xc0,0xe4,0x0a,0x88,0x36,0x3a,0xa0,0x71,0x43,0x8a,0xa8,0xbd,0xe9,0x23,0x54,0x8e,
    0x6b,0xd3,0x34,0x54,0x62,0x6f,0x3f,0x66,0xc4,0x8c,0x88,0x2e,0xa6,0x75,0x73,0x46
}};
typedef struct { pvr_sprite_hdr_t header; pvr_sprite_txr_t sprite; } packet_t;
_Static_assert(sizeof(packet_t) == 96, "one TA sprite and material");

static struct {
    dotr_vram_read_t read, dark_read;
    pvr_txr_surface_t surface, smoke, dark;
    pvr_sprite_hdr_t headers[2];
    pvr_poly_hdr_t materials[4];
    uint8_t kinds[LIMIT], sorted[LIMIT];
    bool jitter, ripple, billboard, sway, arc;
    const uint8_t *burst, *orbit;
    unsigned emitter, fountain, weather;
    uint32_t medium;
    bool ready, smoke_ready, dark_ready, destiny;
    unsigned warming;
    dotr_field_packet_buffer_t *out;
    packet_t *packets;
    float x,y;
    unsigned count;
    int error;
    uint16_t keys[LIMIT], order[LIMIT];
} pool;

static int compile_material_filtered(pvr_poly_hdr_t *dest, const pvr_txr_surface_t *surface,
                                 uint32_t fmt, int width, int height, bool additive, bool clamp,
                                 pvr_filter_mode_t filter) {
    pvr_poly_cxt_t poly;
    pvr_poly_cxt_txr(&poly,PVR_LIST_TR_POLY,fmt,width,height,surface->vram,filter);
    poly.gen.culling=PVR_CULLING_NONE;
    poly.gen.fog_type=PVR_FOG_DISABLE;
    poly.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    poly.depth.write=PVR_DEPTHWRITE_DISABLE;
    poly.blend.src=PVR_BLEND_SRCALPHA;
    poly.blend.dst=additive ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
    poly.txr.env=PVR_TXRENV_MODULATEALPHA;
    poly.txr.uv_clamp=clamp ? PVR_UVCLAMP_UV : PVR_UVCLAMP_NONE;
    pvr_poly_compile(dest,&poly);
    uint32_t words[8];
    memcpy(words,dest,sizeof(words));
    if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
    return 0;
}

static int compile_material_mode(pvr_poly_hdr_t *dest, const pvr_txr_surface_t *surface,
                                 uint32_t fmt, int width, int height, bool additive, bool clamp) {
    return compile_material_filtered(dest,surface,fmt,width,height,additive,clamp,PVR_FILTER_BILINEAR);
}

static int compile_material(pvr_poly_hdr_t *dest, const pvr_txr_surface_t *surface,
                            uint32_t fmt, int width, int height, bool additive) {
    return compile_material_mode(dest,surface,fmt,width,height,additive,true);
}

static int prepare_cells(uint32_t medium) {
    if(!medium || (pool.medium && pool.medium != medium)) return -ESTALE;
    if(pool.ready) return 0;
    pool.medium = medium;
    if(!pool.surface.vram && pvr_txr_surface_alloc(&pool.surface,128,64,
            PVR_TXR_SURFACE_ARGB4444,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    int rc = dotr_ready_texture_step(&pool.read,"/cd/UI/BATPOOL.PVR",16384,&cells,&pool.surface,0);
    if(rc) return rc;
    uint32_t fmt = pvr_txr_surface_pvr_format(&pool.surface);
    if(fmt == UINT32_MAX) return -EBADMSG;
    for(unsigned i=0; i<2; ++i) {
        pvr_sprite_cxt_t c;
        pvr_sprite_cxt_txr(&c,PVR_LIST_TR_POLY,fmt,64,64,
                           (uint8_t *)pool.surface.vram + i*8192,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.blend.src=PVR_BLEND_SRCALPHA;
        c.blend.dst=PVR_BLEND_INVSRCALPHA;
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp=PVR_UVCLAMP_UV;
        pvr_sprite_compile(&pool.headers[i],&c);

        /* Same storage, but the rotating particles address all eight cells. */
        rc=compile_material(&pool.materials[i],&pool.surface,fmt,128,64,i!=0);
        if(rc) return rc;
    }
    pool.ready=true;
    return 0;
}

static int prepare_c_scene(uint32_t medium,unsigned mask);
static int close_c_scene(void);
static int prepare_b_mesh(uint32_t medium,unsigned selector);
static int prepare_rain(uint32_t medium,unsigned card);
static int close_rain(void);
static int prepare_ripples(uint32_t medium);
static int fountain_index(unsigned recipe);
static int prepare_fountain(uint32_t medium, unsigned index);
static int close_fountain(void);
static int arc_index(unsigned recipe);
static int prepare_arc(uint32_t medium,unsigned index);
static int close_arc(void);
static int prepare_billboards(uint32_t medium);
static int prepare_sway(uint32_t medium);
static int close_billboards(void);
static int prepare_emitters(uint32_t medium, unsigned needed);
static int close_emitters(void);
static int finish_emitters(dotr_field_packet_buffer_t *out);
static int close_ripples(void);
static int finish_ripples(dotr_field_packet_buffer_t *out);
static const uint8_t *burst_slots(unsigned mask);
static int prepare_burst(uint32_t medium,const uint8_t *slots);
static int close_burst(void);
static const uint8_t *orbit_slots(unsigned mask);
static int prepare_orbit(uint32_t medium,const uint8_t *slots);
static int close_orbit(void);

static int prepare_dark(void) {
    if(pool.dark_ready) return 0;
    int rc;
    if(!pool.dark.vram && pvr_txr_surface_alloc(&pool.dark,128,64,
            PVR_TXR_SURFACE_ARGB4444,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    rc=dotr_ready_texture_step(&pool.dark_read,"/cd/UI/BATDARK.PVR",16384,&dark_cells,&pool.dark,0);
    if(rc) return rc;
    uint32_t fmt=pvr_txr_surface_pvr_format(&pool.dark);
    if(fmt==UINT32_MAX) return -EBADMSG;
    rc=compile_material(&pool.materials[3],&pool.dark,fmt,128,64,false);
    if(!rc) pool.dark_ready=true;
    return rc;
}

static int service_destiny(uint32_t medium, unsigned needed);

int dotr_battle_pool_service(uint32_t medium, unsigned needed) {
    int warm=service_destiny(medium,needed);
    if(warm || !needed) return warm;
    const unsigned card=((needed>>12)&1023u)-900u;
    if(needed && needed==dotr_battle_rain_mask(card)) return prepare_rain(medium,card);
    if(((needed>>12)&1023u)>=850 && ((needed>>12)&1023u)<900)
        return prepare_c_scene(medium,needed);
    unsigned encoded=(needed>>12)&1023u;
    unsigned selector=(1u<<16)|(encoded>=960 ? encoded-110u : encoded);
    if(needed && needed==dotr_b_mesh_mask(selector)) return prepare_b_mesh(medium,selector);
    int index=arc_index(needed);
    if(index>=0) return prepare_arc(medium,(unsigned)index);
    index=fountain_index(needed);
    if(index>=0) return prepare_fountain(medium,(unsigned)index);
    const uint8_t *orbit=orbit_slots(needed);
    if(orbit) return prepare_orbit(medium,orbit);
    const uint8_t *slots=burst_slots(needed);
    if(slots) return prepare_burst(medium,slots);
    if(needed == DOTR_POOL_RISE || needed == (DOTR_POOL_CELLS|DOTR_POOL_RING))
        return prepare_emitters(medium,needed);
    if(needed == DOTR_POOL_RIPPLE) return prepare_ripples(medium);
    if(needed == DOTR_POOL_BILLBOARD) return prepare_billboards(medium);
    if(needed == DOTR_POOL_SWAY) return prepare_sway(medium);
    if(needed!=DOTR_POOL_CELLS && needed!=(DOTR_POOL_CELLS|DOTR_POOL_SMOKE) &&
       needed!=(DOTR_POOL_CELLS|DOTR_POOL_DARK))
        return -EINVAL;
    int rc=prepare_cells(medium);
    if(!rc && (needed & DOTR_POOL_DARK)) return prepare_dark();
    if(rc || !(needed & DOTR_POOL_SMOKE) || pool.smoke_ready) return rc;
    /* The first transfer has retired; reuse its reader, not its live texture. */
    if(!pool.smoke.vram && pvr_txr_surface_alloc(&pool.smoke,256,64,
            PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)
        return errno ? -errno : -ENOMEM;
    rc=dotr_ready_texture_step(&pool.read,"/cd/UI/BATSMOKE.PVR",32768,&smoke_cells,&pool.smoke,0);
    if(rc) return rc;
    uint32_t fmt=pvr_txr_surface_pvr_format(&pool.smoke);
    if(fmt==UINT32_MAX) return -EBADMSG;
    rc=compile_material(&pool.materials[2],&pool.smoke,fmt,256,64,true);
    if(!rc) pool.smoke_ready=true;
    return rc;
}

int dotr_battle_pool_close(void) {
    if(pool.out) return -EBUSY;
    int rc=dotr_ready_texture_drain(&pool.read);
    if(rc) return rc;
    rc=dotr_ready_texture_drain(&pool.dark_read);
    if(rc) return rc;
    rc=close_c_scene();
    if(rc) return rc;
    rc=close_rain();
    if(rc) return rc;
    rc=close_ripples();
    if(rc) return rc;
    rc=close_emitters();
    if(rc) return rc;
    rc=close_billboards();
    if(rc) return rc;
    rc=close_burst();
    if(rc) return rc;
    rc=close_orbit();
    if(rc) return rc;
    rc=close_arc();
    if(rc) return rc;
    rc=close_fountain();
    if(rc) return rc;
    if(pool.surface.vram) pvr_txr_surface_release(&pool.surface);
    if(pool.smoke.vram) pvr_txr_surface_release(&pool.smoke);
    if(pool.dark.vram) pvr_txr_surface_release(&pool.dark);
    memset(&pool,0,sizeof(pool));
    return 0;
}

static int begin_span(dotr_field_packet_buffer_t *out,float x,float y,bool ripple) {
    if(pool.out) return -EBUSY;
    if(!out || !out->packets || out->bytes>out->capacity ||
       (((uintptr_t)out->packets | out->bytes)&31))
        return -EINVAL;
    pool.out=out;
    pool.packets=(void *)((uint8_t *)out->packets+out->bytes);
    pool.x=x;
    pool.y=y;
    pool.count=0;
    pool.jitter=false;
    pool.emitter=0;
    pool.fountain=0;
    pool.arc=false;
    pool.weather=0;
    pool.billboard=false;
    pool.sway=false;
    pool.burst=NULL;
    pool.orbit=NULL;
    pool.ripple=ripple;
    pool.error=0;
    return 0;
}

int dotr_battle_pool_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    return pool.ready ? begin_span(out,x,y,false) : -ESTALE;
}

static unsigned gain(uint8_t c) { return c>=128 ? 255 : 2u*c; }

int dotr_battle_jitter_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    int rc=dotr_battle_pool_begin(out,x,y);
    if(!rc) pool.jitter=true;
    return rc;
}

#include "battle_jitter.inc"
#include "battle_ripple.inc"
#include "battle_emitter.inc"
#include "battle_billboard.inc"
#include "battle_burst.inc"
#include "battle_orbit.inc"
#include "battle_fountain.inc"
#include "battle_arc.inc"
#include "battle_weather.inc"
#include "battle_rain.inc"
#include "battle_c_scene.inc"

void dotr_battle_hint_destiny(void) {
    pool.destiny=true;
}

/* Borrow the existing sheet reader between the module request and the
 * first draw. Only start work on idle frames. A real request can displace
 * the hint, but must collect the one outstanding transfer before reuse. */
static int service_destiny(uint32_t medium, unsigned needed) {
    if(!pool.destiny) return 0;
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    if(!pool.warming) {
        const unsigned missing=c_surfaces(625)&~scene.ready;
        if(needed || !missing) {
            pool.destiny=false;
            return 0;
        }
        if(pool.out || scene.read.request || scene.progress || !dotr_file_exact_idle()) return 0;
        pool.medium=medium;
        pool.warming=__builtin_ctz(missing);
    }
    const unsigned slot=pool.warming;
    int rc=prepare_view(slot);
    if(rc==-EAGAIN) {
        /* A busy queue may have refused admission. No reader to collect. */
        if(!scene.read.request && !scene.progress) {
            pool.warming=0;
            if(needed) pool.destiny=false;
            return 0;
        }
        return needed ? rc : 0;
    }
    pool.warming=0;
    if(rc<0) {
        /* A retired speculative failure leaves the normal demand path
         * responsible for retry and diagnosis. Never publish a partial. */
        if(scene.read.request) return rc;
        scene.progress=0;
        if(scene.view[slot].vram) pvr_txr_surface_release(&scene.view[slot]);
        scene.view[slot]=(pvr_txr_surface_t){0};
    }
    if(rc || needed) pool.destiny=false;
    return 0;
}

void dotr_battle_particle_record(unsigned texture,unsigned blend,unsigned mode,
    unsigned frame,unsigned rotation,unsigned rgba,unsigned xy,unsigned depth,
    unsigned order,float half) {
    if(!pool.out || pool.error) return;
    /* B096 uses only slot 0 and mode 5. V wraps at 64 even though
     * the source animation advances through a second row. */
    if(pool.jitter || pool.ripple || pool.emitter || pool.billboard || pool.burst || pool.orbit || pool.fountain || pool.arc ||
       texture || blend!=1 || mode!=5 || frame>3 || rotation>3 ||
       !(half>-32768 && half<32768)) {
        pool.error=-ENOTSUP;
        return;
    }
    if(!(rgba>>24) || !half) return;
    if(pool.count==SPRITE_LIMIT || (pool.count+1)*sizeof(packet_t)>pool.out->capacity-pool.out->bytes) {
        pool.error=-ENOSPC;
        return;
    }
    float cx=(uint16_t)xy,cy=xy>>16;
    float x[2]={(uint16_t)(int)(cx-half)*0.0625f-pool.x,(uint16_t)(int)(cx+half)*0.0625f-pool.x};
    float y[2]={(uint16_t)(int)(cy-half)*0.0625f-pool.y,(uint16_t)(int)(cy+half)*0.0625f-pool.y};
    static const uint8_t turns[4][4]={{0,1,2,3},{2,0,3,1},{3,2,1,0},{1,3,0,2}};
    const uint8_t *r=turns[rotation];
    float z=dotr_u32_float(depth)*0x1p-24f;
    pool.keys[pool.count]=dotr_effect_ot_key(order);
    packet_t *p=&pool.packets[pool.count++];
    p->header=pool.headers[frame&1];
    p->header.argb=(gain(rgba>>24)<<24)|(gain(rgba)<<16)|(gain(rgba>>8)<<8)|gain(rgba>>16);
    p->sprite=(pvr_sprite_txr_t){
        .flags=PVR_CMD_VERTEX_EOL,
        .ax=x[r[2]&1],.ay=y[r[2]>>1],.az=z,
        .bx=x[r[0]&1],.by=y[r[0]>>1],.bz=z,
        .cx=x[r[1]&1],.cy=y[r[1]>>1],.cz=z,
        .dx=x[r[3]&1],.dy=y[r[3]>>1],
        .auv=PVR_PACK_16BIT_UV(0.0f,1.0f),.buv=PVR_PACK_16BIT_UV(0.0f,0.0f),
        .cuv=PVR_PACK_16BIT_UV(1.0f,0.0f),
    };
}

int dotr_battle_pool_flare_tail(dotr_field_packet_buffer_t *tail) {
    if(!pool.out || (!pool.arc && !dotr_b_mesh_mask(pool.weather))) return -ESTALE;
    if(!tail || tail->bytes || !tail->packets) return -EINVAL;
    if(pool.error) return pool.error;
    orbit_quad_t *q=(void *)pool.packets;
    unsigned kept=0;
    const size_t size=sizeof(pvr_poly_hdr_t)+sizeof(*q);
    for(unsigned i=0;i<pool.count;++i) kept+=!q[i].v[0].oargb;
    if(kept>tail->capacity/size) return -ENOSPC;
    kept=0;
    /* Earlier equal keys follow the anchor, in reverse submission order.
     * All nonzero keys stay in the ordinary sorter. */
    for(unsigned i=pool.count;i--;) {
        if(q[i].v[0].oargb) continue;
        unsigned k=q[i].v[1].oargb;
        if((pool.arc && k!=12) || (!pool.arc && k>=scene.material_count))
            return -ENOTSUP;
        uint8_t *dst=(uint8_t *)tail->packets+tail->bytes;
        memcpy(dst,pool.arc ? &arc.headers[k] : &scene.headers[k],sizeof(pvr_poly_hdr_t));
        q[i].v[1].oargb=0;
        memcpy(dst+sizeof(pvr_poly_hdr_t),&q[i],sizeof(*q));
        tail->bytes+=size;
    }
    for(unsigned i=0;i<pool.count;++i)
        if(q[i].v[0].oargb) q[kept++]=q[i];
    pool.count=kept;
    return 0;
}

int dotr_battle_pool_finish(int invocation) {
    if(!pool.out) return -ESTALE;
    dotr_field_packet_buffer_t *out=pool.out;
    pool.out=NULL;
    if(dotr_c_scene_mask(pool.weather) || dotr_b_mesh_mask(pool.weather)) return finish_c_scene(out,invocation);
    if(pool.billboard) return finish_billboards(out,invocation);
    if(invocation || pool.error) return invocation ? invocation : pool.error;
    if((uint8_t *)out->packets + out->bytes != (uint8_t *)pool.packets) return -ESTALE;
    if(pool.ripple) return finish_ripples(out);
    if(pool.emitter) return finish_emitters(out);
    if(pool.burst) return finish_burst(out);
    if(pool.orbit) return finish_orbit(out);
    if(dotr_battle_rain_mask(pool.weather)) return finish_rain(out);
    if(pool.arc) return finish_arc(out);
    if(pool.fountain) return finish_fountain(out);
    if(pool.jitter) {
        if(pool.sway) {
            const pvr_poly_hdr_t *materials[]={&sway.headers[0],&sway.headers[1],&sway.headers[2]};
            return dotr_effect_finish_quads(out,pool.keys,pool.kinds,pool.count,
                                            materials,pool.order,pool.sorted);
        }
        const pvr_poly_hdr_t *materials[]={&pool.materials[0],&pool.materials[1],
                                          &pool.materials[2],&pool.materials[3]};
        return dotr_effect_finish_quads(out,pool.keys,pool.kinds,pool.count,
                                        materials,pool.order,pool.sorted);
    }
    dotr_effect_order(pool.keys,pool.count,pool.order);
    dotr_effect_permute_sprites((uint8_t *)pool.packets,pool.order,pool.count);
    out->bytes+=pool.count*sizeof(packet_t);
    return 0;
}
