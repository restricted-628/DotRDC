#include "battle_pool.h"
#include "ready_texture_read.h"
#include "practice_effect_order.h"
#include <math.h>

enum { LIMIT = 500 };
static const dotr_model_extent_t cells = {0, 16384, 16384, {
    0x44,0xd8,0x9d,0x01,0x21,0x74,0xbf,0xc5,0x47,0x24,0xc2,0x89,0xb1,0xd7,0x87,0xfb,
    0x74,0xa6,0xa8,0x21,0xd2,0xdb,0xec,0xd4,0x41,0xbc,0x24,0xce,0xeb,0xc0,0x27,0x1d
}};
typedef struct { pvr_sprite_hdr_t header; pvr_sprite_txr_t sprite; } packet_t;
_Static_assert(sizeof(packet_t) == 96, "one TA sprite and material");

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surface;
    pvr_sprite_hdr_t headers[2];
    uint32_t medium;
    bool ready;
    dotr_field_packet_buffer_t *out;
    packet_t *packets;
    float x,y;
    unsigned count;
    int error;
    uint16_t keys[LIMIT], order[LIMIT];
} pool;

int dotr_battle_pool_service(uint32_t medium) {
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
    }
    pool.ready=true;
    return 0;
}

int dotr_battle_pool_close(void) {
    if(pool.out) return -EBUSY;
    int rc=dotr_ready_texture_drain(&pool.read);
    if(rc) return rc;
    if(pool.surface.vram) pvr_txr_surface_release(&pool.surface);
    memset(&pool,0,sizeof(pool));
    return 0;
}

int dotr_battle_pool_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    if(!pool.ready) return -ESTALE;
    if(pool.out) return -EBUSY;
    if(!out || !out->packets || out->bytes>out->capacity ||
       (((uintptr_t)out->packets | out->bytes)&31) || !isfinite(x) || !isfinite(y))
        return -EINVAL;
    pool.out=out;
    pool.packets=(void *)((uint8_t *)out->packets+out->bytes);
    pool.x=x;
    pool.y=y;
    pool.count=0;
    pool.error=0;
    return 0;
}

static unsigned gain(uint8_t c) { return c>=128 ? 255 : 2u*c; }

void dotr_battle_particle_record(unsigned texture,unsigned blend,unsigned mode,
    unsigned frame,unsigned rotation,unsigned rgba,unsigned xy,unsigned depth,
    unsigned order,float half) {
    if(!pool.out || pool.error) return;
    /* B096 uses only slot 0 and mode 5. V wraps at 64 even though
     * the source animation advances through a second row. */
    if(texture || blend!=1 || mode!=5 || frame>3 || rotation>3 ||
       !(half>-32768 && half<32768)) {
        pool.error=-ENOTSUP;
        return;
    }
    if(!(rgba>>24) || !half) return;
    if(pool.count==LIMIT || (pool.count+1)*sizeof(packet_t)>pool.out->capacity-pool.out->bytes) {
        pool.error=-ENOSPC;
        return;
    }
    float cx=(uint16_t)xy,cy=xy>>16;
    float x[2]={(uint16_t)(int)(cx-half)*0.0625f-pool.x,(uint16_t)(int)(cx+half)*0.0625f-pool.x};
    float y[2]={(uint16_t)(int)(cy-half)*0.0625f-pool.y,(uint16_t)(int)(cy+half)*0.0625f-pool.y};
    static const uint8_t turns[4][4]={{0,1,2,3},{2,0,3,1},{3,2,1,0},{1,3,0,2}};
    const uint8_t *r=turns[rotation];
    float z=depth*0x1p-24f;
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

int dotr_battle_pool_finish(int invocation) {
    if(!pool.out) return -ESTALE;
    dotr_field_packet_buffer_t *out=pool.out;
    pool.out=NULL;
    if(invocation || pool.error) return invocation ? invocation : pool.error;
    if((uint8_t *)out->packets + out->bytes != (uint8_t *)pool.packets) return -ESTALE;
    dotr_effect_order(pool.keys,pool.count,pool.order);
    for(unsigned i=0;i<pool.count;++i) {
        if(pool.order[i]==i) continue;
        packet_t saved=pool.packets[i];
        unsigned j=i;
        while(pool.order[j]!=i) {
            unsigned next=pool.order[j];
            pool.packets[j]=pool.packets[next];
            pool.order[j]=j;
            j=next;
        }
        pool.packets[j]=saved;
        pool.order[j]=j;
    }
    out->bytes+=pool.count*sizeof(packet_t);
    return 0;
}
