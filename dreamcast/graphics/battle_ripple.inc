/* Eleven cone bursts share three attacking-model surfaces. No palettes
 * or decoded staging: transfer each exact band into its final allocation. */
#include "dreamcast/battle_ripple.h"

static const dotr_model_extent_t ripple_ranges[] = {
    {0,32768,32768, {
        0xb4,0xd7,0x62,0x1e,0x50,0x14,0x20,0x65,0x1a,0x3f,0x87,0xd3,0x60,0xd7,0xca,0xf8,
        0xf6,0xf7,0xbc,0x97,0xd0,0x05,0xd0,0xca,0x82,0x30,0x25,0xfb,0xa9,0x18,0x72,0x52}},
    {32768,16384,16384, {
        0x9f,0x93,0xa0,0xc8,0x7a,0xa3,0xae,0xc2,0x28,0x52,0xe9,0xec,0xf6,0x6e,0x37,0xc4,
        0x01,0xe0,0xf7,0x14,0x54,0x25,0xbf,0x47,0xfb,0x34,0x74,0xa9,0xa3,0x22,0xd4,0xde}},
    {49152,16384,16384, {
        0xa8,0x4d,0x5a,0xe1,0x42,0x68,0x46,0x93,0x41,0x8c,0xd6,0xb6,0x7d,0x6e,0x2a,0x3a,
        0x3d,0xaf,0x64,0x9c,0xe5,0x2a,0xed,0xe8,0xc0,0xe6,0x12,0x47,0x00,0xbf,0x3c,0x46}},
};

static struct {
    dotr_vram_read_t read;
    pvr_txr_surface_t surface[3];
    unsigned loaded;
    pvr_poly_hdr_t mesh;
    pvr_sprite_hdr_t sprite[3];
} ripple;

static int prepare_ripples(uint32_t medium) {
    if(!medium || (pool.medium && medium!=pool.medium)) return -ESTALE;
    pool.medium=medium;
    while(ripple.loaded<3) {
        const unsigned i=ripple.loaded;
        pvr_txr_surface_t *s=&ripple.surface[i];
        int h=i ? 64 : 128;
        if(!s->vram && pvr_txr_surface_alloc(s,128,h,PVR_TXR_SURFACE_ARGB4444,
                                             PVR_TXR_SURFACE_TWIDDLED,false)<0)
            return errno ? -errno : -ENOMEM;
        int rc=dotr_ready_texture_step(&ripple.read,"/cd/UI/BATRIP.PVR",65536,
                                       &ripple_ranges[i],s,0);
        if(rc) return rc;
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        if(!i) {
            pvr_poly_cxt_t c;
            pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,fmt,128,h,s->vram,PVR_FILTER_BILINEAR);
            c.gen.culling=PVR_CULLING_NONE;
            c.gen.fog_type=PVR_FOG_DISABLE;
            c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
            c.depth.write=PVR_DEPTHWRITE_DISABLE;
            c.blend.src=PVR_BLEND_SRCALPHA;
            c.blend.dst=PVR_BLEND_INVSRCALPHA;
            c.txr.env=PVR_TXRENV_MODULATEALPHA;
            c.txr.uv_clamp=PVR_UVCLAMP_NONE;
            pvr_poly_compile(&ripple.mesh,&c);
            uint32_t words[8];
            memcpy(words,&ripple.mesh,sizeof(words));
            if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
        } else {
            /* B243 also uses ordinary alpha with its second particle sheet. */
            for(unsigned kind=i;kind<=(i==1?1:3);++kind) {
                pvr_sprite_cxt_t c;
                pvr_sprite_cxt_txr(&c,PVR_LIST_TR_POLY,fmt,128,h,s->vram,PVR_FILTER_BILINEAR);
                c.gen.culling=PVR_CULLING_NONE;
                c.gen.fog_type=PVR_FOG_DISABLE;
                c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
                c.depth.write=PVR_DEPTHWRITE_DISABLE;
                c.blend.src=PVR_BLEND_SRCALPHA;
                c.blend.dst=kind==DOTR_RIPPLE_DARK ? PVR_BLEND_INVSRCALPHA : PVR_BLEND_ONE;
                c.txr.env=PVR_TXRENV_MODULATEALPHA;
                c.txr.uv_clamp=PVR_UVCLAMP_UV;
                pvr_sprite_compile(&ripple.sprite[kind-1],&c);
            }
        }
        ++ripple.loaded;
    }
    return 0;
}

static int close_ripples(void) {
    int rc=dotr_ready_texture_drain(&ripple.read);
    if(rc) return rc;
    for(unsigned i=0;i<3;++i)
        if(ripple.surface[i].vram) pvr_txr_surface_release(&ripple.surface[i]);
    memset(&ripple,0,sizeof(ripple));
    return 0;
}

int dotr_battle_ripple_begin(dotr_field_packet_buffer_t *out,float x,float y) {
    return ripple.loaded==3 ? begin_span(out,x,y,true) : -ESTALE;
}

/* Store compact projected primitives in the unused frame span. No pointers
 * into overlay work survive a call. Finish sorts indices, then expands
 * backwards into that same span, without a second frame-sized allocation. */
typedef struct {
    uint16_t x,y;
    float q;
} ripple_point_t;
typedef struct { float x,y,q; } screen_point_t;
typedef struct {
    screen_point_t p[4];
    uint32_t color[2];
    float u0,u1,v0,v1;
    uint16_t key, kind;
} ripple_item_t;
_Static_assert(sizeof(ripple_item_t)+2*sizeof(uint16_t)<=sizeof(packet_t),
               "ripple and sort indices must fit inside the final sprite");

static ripple_item_t *ripple_next(float depth,unsigned kind) {
    if(pool.count>=UINT16_MAX || (pool.count+1)*sizeof(packet_t)>pool.out->capacity-pool.out->bytes) {
        pool.error=-ENOSPC;
        return NULL;
    }
    ripple_item_t *item=(ripple_item_t *)pool.packets+pool.count++;
    item->key=depth>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)depth;
    item->kind=kind;
    return item;
}

static uint32_t ripple_color(uint32_t color,unsigned alpha) {
    return (gain(alpha)<<24)|(gain(color)<<16)|(gain(color>>8)<<8)|gain(color>>16);
}

static inline screen_point_t project_view(const float v[4]) {
    if(!(v[3]>0)) return (screen_point_t){0};
    float q=1.f/v[3], x=v[0]*q, y=v[1]*q, z=v[2]*q;
    if(!(x>=0 && x<=4095 && y>=0 && y<=4095 && z>=1 && z<=16777215))
        return (screen_point_t){0};
    return (screen_point_t){x,y,q};
}

static inline screen_point_t project_screen(const float v[4]) {
    screen_point_t p=project_view(v);
    p.x-=pool.x;
    p.y-=pool.y;
    return p;
}

/* Some effect bodies still address the fixed-point components directly. */
static ripple_point_t ripple_project(const float v[4]) {
    screen_point_t p=project_view(v);
    return (ripple_point_t){(unsigned)(16*p.x),(unsigned)(16*p.y),p.q};
}

void dotr_ripple_grid(const void *points,const void *matrix,float scroll,uint32_t color) {
    if(!pool.out || pool.error) return;
    if(!pool.ripple || !points || !matrix || !isfinite(scroll)) {
        pool.error=-EINVAL;
        return;
    }
    /* Adjacent cells share corners. Transform 17 rows once, retaining
     * only the previous and current row (including unrounded W for order). */
    screen_point_t row[2][17];
    float w[2][17];
    uint32_t previous=0;
    for(unsigned k=0;k<=16;++k) {
        _Alignas(16) float v[17][4];
        unsigned b=k&1, a=b^1;
        dotr_geom_draw_vectors(v,matrix,(const uint8_t *)points+k*sizeof(v),17);
        for(unsigned j=0;j<=16;++j) {
            row[b][j]=project_screen(v[j]);
            w[b][j]=v[j][3];
        }
        uint32_t current=ripple_color(color,((16-k)*(color>>24))>>4);
        if(k) for(unsigned j=0;j<16;++j) {
            const screen_point_t *p=&row[a][j], *q=&row[b][j];
            if(!p[0].q || !p[1].q || !q[0].q || !q[1].q) continue;
            if(!sh4der_tri_area_px_ok(p[0].x,p[0].y,p[1].x,p[1].y,q[0].x,q[0].y,1.f/256) &&
               !sh4der_tri_area_px_ok(p[1].x,p[1].y,q[0].x,q[0].y,q[1].x,q[1].y,1.f/256)) continue;
            float depth=(w[a][j]+w[a][j+1]+w[b][j]+w[b][j+1])*0.25f;
            ripple_item_t *d=ripple_next(depth,0);
            if(!d) return;
            d->p[0]=p[0]; d->p[1]=p[1]; d->p[2]=q[0]; d->p[3]=q[1];
            d->color[0]=previous; d->color[1]=current;
            d->u0=(k-1)*0.0625f+scroll; d->u1=k*0.0625f+scroll;
            d->v0=j*0.0625f; d->v1=(j+1)*0.0625f;
        }
        previous=current;
    }
}

void dotr_ripple_sprite(const void *corners,const void *matrix,unsigned x,unsigned y,
                        unsigned material,uint32_t color) {
    if(!pool.out || pool.error) return;
    if(!pool.ripple || !corners || !matrix || x>96 || y>32 || (x|y)&31 ||
       material<DOTR_RIPPLE_PUFF || material>DOTR_RIPPLE_DARK) {
        pool.error=-EINVAL;
        return;
    }
    if(!(color>>24)) return;
    _Alignas(16) float v[2][4];
    dotr_geom_transform_points(v,matrix,corners,2);
    screen_point_t a=project_screen(v[0]), b=project_screen(v[1]);
    if(!a.q || !b.q || a.x==b.x || a.y==b.y) return;
    ripple_item_t *d=ripple_next((v[0][3]+v[1][3])*0.5f,material);
    if(!d) return;
    *d=(ripple_item_t){.key=d->key,.kind=material,.p={a,b},
        .color={ripple_color(color,color>>24)},.u0=x/128.f,.u1=(x+32)/128.f,
        .v0=y/64.f,.v1=(y+32)/64.f};
}

/* Stable two-pass radix over the 12-bit depth key. Start with reversed
 * insertions, so coincident depths match the authored last-in-first-out. */
static void ripple_order(ripple_item_t *items,unsigned n) {
    uint16_t *a=(void *)(items+n), *b=a+n;
    for(unsigned i=0;i<n;++i) a[i]=n-1-i;
    for(unsigned shift=0;shift<12;shift+=6) {
        unsigned pos[64]={0};
        for(unsigned i=0;i<n;++i) ++pos[(items[i].key>>shift)&63];
        unsigned sum=0;
        for(unsigned k=64;k--;) {
            unsigned length=pos[k];
            pos[k]=sum;
            sum+=length;
        }
        for(unsigned i=0;i<n;++i) {
            unsigned index=a[i];
            b[pos[(items[index].key>>shift)&63]++]=index;
        }
        uint16_t *tmp=a; a=b; b=tmp;
    }
    for(unsigned i=0;i<n;++i) {
        if(a[i]==i) continue;
        ripple_item_t saved=items[i];
        unsigned j=i;
        while(a[j]!=i) {
            unsigned next=a[j];
            items[j]=items[next];
            a[j]=j;
            j=next;
        }
        items[j]=saved;
        a[j]=j;
    }
}

static int finish_ripples(dotr_field_packet_buffer_t *out) {
    unsigned n=pool.count;
    if(!n) return 0;
    ripple_item_t *items=(void *)pool.packets;
    ripple_order(items,n);
    size_t bytes=0;
    for(unsigned i=0;i<n;++i) {
        bytes+=items[i].kind ? sizeof(packet_t) : 4*sizeof(pvr_vertex_t);
        if(!items[i].kind && (!i || items[i-1].kind)) bytes+=sizeof(ripple.mesh);
    }
    if(bytes>out->capacity-out->bytes) return -ENOSPC;
    uint8_t *end=(uint8_t *)items+bytes;
    for(unsigned i=n;i--;) {
        ripple_item_t d=items[i];
        if(d.kind) {
            end-=sizeof(packet_t);
            packet_t *p=(void *)end;
            p->header=ripple.sprite[d.kind-1];
            p->header.argb=d.color[0];
            float x0=d.p[0].x, x1=d.p[1].x;
            float y0=d.p[0].y, y1=d.p[1].y;
            float q=d.p[1].q;
            p->sprite=(pvr_sprite_txr_t){
                .flags=PVR_CMD_VERTEX_EOL,
                .ax=x0,.ay=y1,.az=q,.bx=x0,.by=y0,.bz=q,
                .cx=x1,.cy=y0,.cz=q,.dx=x1,.dy=y1,
                .auv=PVR_PACK_16BIT_UV(d.u0,d.v1),.buv=PVR_PACK_16BIT_UV(d.u0,d.v0),
                .cuv=PVR_PACK_16BIT_UV(d.u1,d.v0)};
        } else {
            end-=4*sizeof(pvr_vertex_t);
            pvr_vertex_t *v=(void *)end;
            for(unsigned j=0;j<4;++j)
                v[j]=(pvr_vertex_t){.flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=d.p[j].x,.y=d.p[j].y,.z=d.p[j].q,
                    .u=j&2 ? d.u1 : d.u0,.v=j&1 ? d.v1 : d.v0,.argb=d.color[j>>1]};
            if(!i || items[i-1].kind) {
                end-=sizeof(ripple.mesh);
                memcpy(end,&ripple.mesh,sizeof(ripple.mesh));
            }
        }
    }
    out->bytes+=bytes;
    return 0;
}
