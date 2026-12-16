/* Immutable sheets are shared by exact range. Only the packet headers
 * are recompiled on selection; retained frames already own their copies. */
#include "dreamcast/battle_fountain.h"
#include "dreamcast/effect_cell.h"
#include "dreamcast/effect_billboard.h"

static const dotr_model_extent_t fountain_ranges[]={
    {0,16384,16384,{
        0xdd,0xec,0xe3,0xbb,0x41,0x60,0x8e,0x1b,0x1c,0xb4,0x17,0xc3,0xf0,0x48,0x41,0x3f,
        0x7a,0x68,0xd4,0x95,0x2c,0x5e,0x69,0xc7,0x65,0x78,0x89,0x4a,0xc7,0x8a,0x86,0x63}},
    {16384,16384,16384,{
        0x1b,0x41,0xec,0x2a,0xac,0x78,0x03,0x1f,0x13,0xd7,0x35,0x5e,0xcf,0xba,0xac,0xeb,
        0x5f,0x86,0x3d,0x08,0x0d,0x09,0xa9,0x85,0x77,0x10,0x6f,0xf5,0xff,0xc5,0xb9,0xa4}},
};

enum { F269, F447, F489, F496, F057, F416, F545, F047, F102, F600, F103, F244, F274, F419 };
static int fountain_index(unsigned recipe) {
    switch(recipe) {
        case DOTR_POOL_RECIPE(57): return F057;
        case DOTR_POOL_RECIPE(416): return F416;
        case DOTR_POOL_RECIPE(269): return F269;
        case DOTR_POOL_RECIPE(447): return F447;
        case DOTR_POOL_RECIPE(489): return F489;
        case DOTR_POOL_RECIPE(496): return F496;
        case DOTR_POOL_RECIPE(545): return F545;
        case DOTR_POOL_RECIPE(47): return F047;
        case DOTR_POOL_RECIPE(102): return F102;
        case DOTR_POOL_RECIPE(600): return F600;
        case DOTR_POOL_RECIPE(103): return F103;
        case DOTR_POOL_RECIPE(244): return F244;
        case DOTR_POOL_RECIPE(274): return F274;
        case DOTR_POOL_RECIPE(419): return F419;
        default: return -1;
    }
}

static struct {
    pvr_txr_surface_t sheet[16];
    dotr_vram_read_t reader;
    bool loaded[16];
    unsigned pending, prepared;
    pvr_poly_hdr_t cells[16], disc;
    uint32_t tint;
    bool history;
    ripple_point_t points[38];
} fountain;

static const dotr_model_extent_t drift_ranges[]={
    {0,2048,2048,{
        0xfa,0xc4,0x77,0x4c,0x68,0x6f,0x56,0xea,0x8a,0x92,0xb9,0xe6,0x60,0x9f,0x22,0x63,
        0xfc,0xad,0x32,0xa5,0x76,0x14,0x52,0x4e,0xcf,0x78,0x41,0xeb,0xd9,0x69,0x26,0x78}},
    {2048,4096,4096,{
        0xe3,0x8c,0xe6,0x88,0x54,0x04,0x01,0xa4,0xc2,0x70,0xdd,0x1d,0x33,0x20,0xd6,0x94,
        0x44,0x4e,0x2e,0xac,0xae,0xc1,0xf9,0xa3,0xf7,0x02,0xfe,0xc5,0x9a,0x53,0x4a,0x9d}},
    {6144,16384,16384,{
        0xc0,0x5e,0x69,0x07,0xb7,0x1f,0x94,0x68,0x52,0x18,0xc2,0xaa,0xd7,0xa5,0x7f,0x94,
        0x9b,0x65,0xde,0xc4,0x59,0xcb,0xfb,0x97,0x85,0x56,0x19,0xdb,0x5e,0x84,0x1a,0x50}},
};

/* 128x128 repeating cylinders, then B102's five 32x64 clamped cells. */
static const dotr_model_extent_t beam_ranges[]={
    {0,32768,32768,{
        0x3d,0xdb,0xba,0x2a,0x37,0xd9,0xcf,0x74,0x27,0xca,0xf6,0x59,0x85,0xec,0xa6,0x7f,
        0xc1,0x63,0xd6,0x69,0x1a,0x77,0x94,0x9d,0x50,0xbb,0x0c,0xe8,0x30,0x4f,0x33,0x1a}},
    {32768,32768,32768,{
        0x59,0x41,0xa5,0x85,0xe9,0x68,0x51,0x7e,0x41,0x9f,0x6d,0xde,0xf9,0x97,0xb6,0x8a,
        0x96,0x5b,0xea,0x53,0x05,0xc0,0x79,0x3d,0x80,0xc0,0x7f,0xe1,0xaa,0x1c,0xfa,0x14}},
    {65536,16384,16384,{
        0x15,0xbb,0xbe,0x4e,0xa6,0x45,0x4d,0x43,0x03,0x9c,0x33,0x43,0x00,0xfe,0xbb,0x4f,
        0x1f,0x19,0xce,0x63,0xb2,0x18,0x78,0xb1,0x44,0x84,0x04,0x3e,0x8c,0x21,0x2a,0x1f}},
    {81920,4096,4096,{
        0x86,0x56,0x25,0x36,0xb1,0xa0,0xdb,0xa2,0xc7,0x1a,0xa9,0x77,0x92,0xbf,0xd1,0x7d,
        0x72,0x0c,0xc1,0xb5,0xbc,0x50,0x14,0xc6,0xf1,0xfa,0xe2,0x6d,0xe0,0xd4,0x19,0xd0}},
};

static bool beam_member(unsigned index) {
    return index==F047 || index==F102 || index==F600;
}

/* Slots 0-4 belong to BATLINE / BATDRIFT. Slot 2 is also the fixed
 * streak for B047/B600. Slots 5-8 follow beam_ranges in disc order. */
static int prepare_beam(unsigned index) {
    for(unsigned i=0;i<(index==F102 ? 3u : 2u);++i) {
        unsigned slot=i ? (index==F102 ? 6+i : 2) : (index==F047 ? 5 : 6);
        pvr_txr_surface_t *s=&fountain.sheet[slot];
        if(!fountain.loaded[slot]) {
            unsigned w=i ? 32 : 128, h=slot==2 ? 32 : slot==8 ? 64 : slot==7 ? 256 : 128;
            if(!s->vram && pvr_txr_surface_alloc(s,w,h,i && index==F102 ? PVR_TXR_SURFACE_ARGB4444 :
                    PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)
                return errno ? -errno : -ENOMEM;
            int rc=slot==2 ?
                dotr_ready_texture_step(&fountain.reader,"/cd/UI/BATDRIFT.PVR",22528,&drift_ranges[0],s,0) :
                dotr_ready_texture_step(&fountain.reader,"/cd/UI/BATBEAM.PVR",86016,&beam_ranges[slot-5],s,0);
            if(rc) return rc;
            fountain.loaded[slot]=true;
        }
        fountain.prepared=0;
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        for(unsigned j=0;j<(slot==7 ? 4u : 1u);++j) {
            pvr_txr_surface_t cell=*s;
            cell.vram=(uint8_t *)s->vram+j*4096;
            unsigned id=i ? (i-1)*4+j : 8;
            int rc=compile_material_mode(&fountain.cells[id],&cell,fmt,i ? 32 : 128,
                                         i ? (slot==2 ? 32 : 64) : 128,true,i!=0);
            if(rc) return rc;
        }
    }
    fountain.prepared=index+1;
    fountain.pending=0;
    return 0;
}

static int prepare_drift(unsigned index) {
    const bool hit=index==F416;
    if(hit) {
        int rc=prepare_cells(pool.medium);
        if(rc) return rc;
    }
    for(unsigned i=hit ? 2 : 0;i<(hit ? 3u : 2u);++i) {
        if(fountain.loaded[i+2]) continue;
        static const unsigned width[]={32,16,128}, height[]={32,128,64};
        pvr_txr_surface_t *s=&fountain.sheet[i+2];
        if(!s->vram && pvr_txr_surface_alloc(s,width[i],height[i],PVR_TXR_SURFACE_ARGB1555,
                PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
        int rc=dotr_ready_texture_step(&fountain.reader,"/cd/UI/BATDRIFT.PVR",22528,
                                       &drift_ranges[i],s,0);
        if(rc) return rc;
        fountain.loaded[i+2]=true;
    }
    fountain.prepared=0;
    for(unsigned i=0;i<(hit ? 16u : 9u);++i) {
        pvr_txr_surface_t cell=hit ? (i>=8 ? pool.surface : fountain.sheet[4]) :
                                    fountain.sheet[i ? 3 : 2];
        uint32_t fmt=pvr_txr_surface_pvr_format(&cell);
        unsigned side=hit || !i ? 32 : 16;
        unsigned block=hit ? (i%4)*2+(i%8)/4 : (i ? i-1 : 0);
        if(fmt==UINT32_MAX) return -EBADMSG;
        cell.vram=(uint8_t *)cell.vram+2*side*side*block;
        int rc=compile_material(&fountain.cells[i],&cell,fmt,side,side,true);
        if(rc) return rc;
    }
    return 0;
}

static bool shower_member(unsigned index) {
    return index>=F103 && index<=F419;
}
static int prepare_shower(unsigned index);

static int prepare_fountain(uint32_t medium,unsigned index) {
    if(!medium || (pool.medium && pool.medium!=medium)) return -ESTALE;
    if(pool.out || (fountain.pending && fountain.pending!=index+1)) return -EBUSY;
    if(fountain.prepared==index+1) return 0;
    pool.medium=medium;
    fountain.pending=index+1;
    if(beam_member(index)) return prepare_beam(index);
    if(index==F447) {
        int rc=prepare_cells(medium);
        if(rc) return rc;
    }
    pvr_txr_surface_t *s;
    if(shower_member(index)) {
        int rc=prepare_shower(index);
        if(rc) return rc;
        s=NULL;
    } else if(index==F057 || index==F416) {
        int rc=prepare_drift(index);
        if(rc) return rc;
        if(index==F057) {
            fountain.prepared=index+1;
            fountain.pending=0;
            return 0;
        }
        s=NULL;
    } else if(index==F269) {
        int rc=prepare_billboard_sheet(medium,1);
        if(rc) return rc;
        s=&billboards.surfaces[1];
    } else if(index==F489) {
        const uint8_t slots[]={ORBIT_615_BASE,ORBIT_NONE,ORBIT_NONE,ORBIT_NONE};
        int rc=prepare_orbit(medium,slots);
        if(rc) return rc;
        s=&orbits.surfaces[ORBIT_615_BASE];
    } else {
        unsigned slot=(index==F447 || index==F545) ? 0 : 1;
        s=&fountain.sheet[slot];
        if(!fountain.loaded[slot]) {
            if(!s->vram && pvr_txr_surface_alloc(s,128,64,PVR_TXR_SURFACE_ARGB1555,
                    PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
            int rc=dotr_ready_texture_step(&fountain.reader,"/cd/UI/BATLINE.PVR",32768,
                                           &fountain_ranges[slot],s,0);
            if(rc) return rc;
            fountain.loaded[slot]=true;
        }
    }
    /* Frames are Y-first Morton quadrants. Packet headers are copied into
     * each retained span, so changing controller needs no second header bank. */
    fountain.prepared=0;
    for(unsigned j=0;s && j<(index==F447 ? 16u : 8u);++j) {
        pvr_txr_surface_t cell=j>=8 ? pool.surface : *s;
        unsigned block=(j%4)*2+(j%8)/4;
        uint32_t fmt=pvr_txr_surface_pvr_format(&cell);
        if(fmt==UINT32_MAX) return -EBADMSG;
        cell.vram=(uint8_t *)cell.vram+2048*block;
        int rc=compile_material(&fountain.cells[j],&cell,fmt,32,32,true);
        if(rc) return rc;
    }
    if(index!=F489) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_col(&c,PVR_LIST_TR_POLY);
        c.gen.shading=PVR_SHADE_GOURAUD;
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        c.blend.src=index==F416 ? PVR_BLEND_INVDESTCOLOR : PVR_BLEND_SRCALPHA;
        c.blend.dst=index==F416 ? PVR_BLEND_ZERO : PVR_BLEND_ONE;
        pvr_poly_compile(&fountain.disc,&c);
        uint32_t words[8];
        memcpy(words,&fountain.disc,sizeof(words));
        if(!sh4der_poly_hdr_ok(words)) return -EBADMSG;
    }
    fountain.prepared=index+1;
    fountain.pending=0;
    return 0;
}

static int close_fountain(void) {
    int rc=dotr_ready_texture_drain(&fountain.reader);
    if(rc) return rc;
    for(unsigned i=0;i<sizeof fountain.sheet/sizeof *fountain.sheet;++i)
        if(fountain.sheet[i].vram) pvr_txr_surface_release(&fountain.sheet[i]);
    memset(&fountain,0,sizeof(fountain));
    return 0;
}

int dotr_battle_fountain_begin(dotr_field_packet_buffer_t *out,float x,float y,unsigned selector) {
    int index=fountain_index(dotr_battle_fountain_mask(selector));
    if(index<0 || fountain.pending || fountain.prepared!=(unsigned)index+1) return -ESTALE;
    int rc=begin_span(out,x,y,false);
    if(!rc) {
        pool.fountain=fountain.prepared;
        fountain.tint=0;
        fountain.history=false;
    }
    return rc;
}

/* First key-zero submission, so it follows the disc and all particles
 * when the field is replayed. Never retain a framebuffer address. */
void dotr_fountain_history(void) {
    if(!pool.out || (pool.fountain!=F545+1 && !beam_member(pool.fountain-1) &&
                     !shower_member(pool.fountain-1)) ||
       pool.count || fountain.tint || fountain.history)
        pool.error=-EINVAL;
    else
        fountain.history=true;
}

bool dotr_battle_pool_has_history(void) {
    return pool.fountain && fountain.history;
}

static bool fountain_visible(ripple_point_t p) {
    return p.q && p.x>=22528 && p.x<=43008 && p.y>=25600 && p.y<=39936;
}

static uint32_t fountain_color(const uint8_t *bgra,unsigned alpha) {
    return (gain(alpha)<<24)|(gain(bgra[2])<<16)|(gain(bgra[1])<<8)|gain(bgra[0]);
}

/* Every row shares its rim with the next. Transform each rim only once,
 * including the seam, and keep the authored depth keys for the line merge. */
void dotr_fountain_beam(void *beam,const void *view) {
    if(!pool.out || pool.error) return;
    unsigned index=pool.fountain-1;
    if(!beam_member(index) || !beam || !view) { pool.error=-EINVAL; return; }
    uint8_t *b=beam,*items;
    int16_t n,phase,count,rows,rect[4];
    unsigned flags;
    float scale,width,speed;
    memcpy(&flags,b+8,4);
    memcpy(&scale,b+12,4);
    memcpy(rect,b+16,8);
    memcpy(&n,b+320,2);
    memcpy(&phase,b+322,2);
    memcpy(&width,b+324,4);
    memcpy(&items,b+328,4);
    memcpy(&count,b+332,2);
    memcpy(&rows,b+334,2);
    memcpy(&speed,b+336,4);
    if(!items || flags!=(index==F047 ? 0x8000u : 0) || rect[0] || rect[1] ||
       rect[2]!=128 || rect[3]!=128 || n!=32 || count!=(index==F102 ? 36 : 20) ||
       rows<0 || phase<0 || phase==32767) { pool.error=-EINVAL; return; }
    if(rows>=count) {
        rows=count-1;
        memcpy(b+334,&rows,2);
    }
    int base=128-phase%128, step=128/count;
    ++phase;
    memcpy(b+322,&phase,2);
    if(rows<2 || !b[7]) return;
    struct rim { ripple_point_t p; float depth; } rim[2][32];
    _Alignas(16) float row[32][4];
    uint32_t color[2];
    for(int i=0;i<=rows;++i) {
        int cur=i&1, prev=1-cur;
        unsigned a=items[16*i+12];
        if(!i || i==rows) a=0;
        color[cur]=fountain_color(b+4,a<b[7] ? a : b[7]);
        float radius=flags ? scale+speed*i : scale;
        for(int j=0;j<32;++j) {
            float xy[2];
            memcpy(xy,b+32+8*j,8);
            row[j][0]=xy[1]*radius;
            row[j][1]=width*i;
            row[j][2]=xy[0]*radius;
        }
        dotr_geom_transform_points(row,view,row,32);
        for(int j=0;j<32;++j)
            rim[cur][j]=(struct rim){ripple_project(row[j]),row[j][3]};
        if(!i || !((color[cur]|color[prev])>>24)) continue;
        for(int j=0;j<32;++j) {
            int k=(j+1)&31;
            struct rim q[]={rim[prev][j],rim[cur][j],rim[prev][k],rim[cur][k]};
            if(!q[0].p.q || !q[1].p.q || !q[2].p.q || !q[3].p.q) continue;
            if(!sh4der_tri_area_px_ok(q[0].p.x,q[0].p.y,q[1].p.x,q[1].p.y,q[2].p.x,q[2].p.y,1.f) &&
               !sh4der_tri_area_px_ok(q[1].p.x,q[1].p.y,q[2].p.x,q[2].p.y,q[3].p.x,q[3].p.y,1.f)) continue;
            if(pool.count>=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES) {
                pool.error=-ENOSPC;
                return;
            }
            pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+pool.count++*4;
            for(int l=0;l<4;++l) {
                v[l]=(pvr_vertex_t){.flags=l==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=q[l].p.x/16.f-pool.x,.y=q[l].p.y/16.f-pool.y,.z=q[l].p.q,
                    .u=(j+(l>>1))/32.f,.v=(base+(i-1+(l&1))*step)/128.f,
                    .argb=color[l&1 ? cur : prev]};
            }
            float z=(q[3].depth+(q[2].depth+(q[0].depth+q[1].depth)))*0.25f;
            v[0].oargb=z>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)z;
            v[1].oargb=8;
        }
    }
}

/* Streaks place the two ends in vertices 0 and 1; ordinary sprites use
 * those vertices for the top edge. Widths are in sixteenths of a pixel. */
static void fountain_quad(const ripple_point_t pos[4],float depth,unsigned material,
                          uint32_t color,unsigned line_height) {
    if(!sh4der_tri_area_px_ok(pos[0].x,pos[0].y,pos[1].x,pos[1].y,pos[2].x,pos[2].y,1.f) &&
       !sh4der_tri_area_px_ok(pos[1].x,pos[1].y,pos[2].x,pos[2].y,pos[3].x,pos[3].y,1.f)) return;
    if(pool.count>=(pool.out->capacity-pool.out->bytes)/DOTR_EFFECT_QUAD_BYTES) {
        pool.error=-ENOSPC;
        return;
    }
    /* B496 packs two 16-row frames per Morton cell. Bias the second
     * frame's leading edge inward to avoid sampling the previous frame. */
    float start_v=0;
    if(line_height==16 && material>=4) {
        start_v=16.5f/32;
        material-=4;
    }
    float edge=pool.fountain==F057+1 ? 15.f/16 : pool.fountain==F416+1 ? 31.f/32 : 1.f;
    if(shower_member(pool.fountain-1) && material==12)
        edge=(pool.fountain==F103+1 || pool.fountain==F274+1) ? 63.f/64 : 31.f/32;
    pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+pool.count++*4;
    for(unsigned i=0;i<4;++i) {
        v[i]=(pvr_vertex_t){.flags=i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x=pos[i].x/16.f-pool.x,.y=pos[i].y/16.f-pool.y,.z=line_height ? pos[0].q : pos[i].q,
            .u=line_height ? (i>>1)*(31.f/32) : (i&1)*edge,
            .v=line_height ? ((i&1) ? (start_v ? 31.f : line_height-1)/(line_height==64 ? 64.f : 32.f) : start_v) : (i>>1)*edge,
            .argb=color};
    }
    v[0].oargb=depth>=DOTR_EFFECT_LAST_OT_KEY ? DOTR_EFFECT_LAST_OT_KEY : (unsigned)depth;
    v[1].oargb=material;
}

static void fountain_line(const void *view,const emitter_point_t *p,bool vertical,float width,
                          float length,uint32_t color,unsigned height) {
    _Alignas(16) float ends[2][4]={{p->x,p->y,p->z,1},{p->x,p->y,p->z,1}};
    if(vertical) ends[1][1]-=length;
    else {
        float norm=__builtin_sqrtf(p->x*p->x+p->y*p->y+p->z*p->z);
        if(!(norm>0)) return;
        for(unsigned j=0;j<3;++j) ends[1][j]+=(ends[0][j]/norm)*-length;
    }
    dotr_geom_transform_points(ends,view,ends,2);
    ripple_point_t a=ripple_project(ends[0]), b=ripple_project(ends[1]);
    if(!fountain_visible(a) || !fountain_visible(b)) return;
    float dx=__builtin_fabsf((float)a.x-b.x),dy=__builtin_fabsf((float)a.y-b.y);
    float half=__builtin_sqrtf(dx*dx+dy*dy)*width/length;
    ripple_point_t pos[4]={a,b,a,b};
    for(unsigned j=0;j<4;++j) {
        float delta=j<2 ? -half : half;
        if(dx>dy) pos[j].y=(uint16_t)(pos[j].y+delta);
        else pos[j].x=(uint16_t)(pos[j].x+delta);
    }
    fountain_quad(pos,(ends[0][3]+ends[1][3])*0.5f,p->frame,color,height);
}

void dotr_fountain_lines(void *population,const void *view) {
    if(!pool.out || pool.error) return;
    if(!pool.fountain || !population || !view) { pool.error=-EINVAL; return; }
    uint8_t *e=population,*points;
    uint32_t flags;
    int16_t rect[8],count;
    float width,length;
    memcpy(&flags,e+4,4);
    memcpy(&points,e+12,4);
    memcpy(rect,e+16,sizeof(rect));
    memcpy(&width,e+32,4);
    memcpy(&length,e+36,4);
    memcpy(&count,e+44,2);
    bool tall=pool.fountain==F102+1;
    unsigned h=pool.fountain==F496+1 ? 16 : tall ? 64 : 32;
    bool fixed=pool.fountain==F057+1 || pool.fountain==F047+1 || pool.fountain==F600+1;
    bool shower=shower_member(pool.fountain-1);
    bool triple=pool.fountain==F545+1;
    bool ring=triple && flags==0x20000003;
    unsigned frames=(fixed || ring) ? 1 : tall ? 5 : 8;
    int expected=shower ? 128 : triple && flags==3 ? 512 : tall && flags!=3 ? 128 : 256;
    if(!points || (flags!=3 && flags!=0x60000003 && !ring && !(shower && flags==0x20000003)) ||
       count!=expected || e[46]!=frames || e[47]!=(tall ? 100 : 0) ||
       rect[2]!=32 || rect[3]!=(int)h || rect[4]!=(fixed ? 176 : 0) ||
       rect[5]!=(fixed ? 96 : ring ? 32 : 0) ||
       rect[6]!=(fixed ? 256 : 128) || rect[7]!=(fixed ? 256 : tall ? 128 : 64) ||
       !(length>0)) { pool.error=-EINVAL; return; }
    for(int i=0;i<count;++i,points+=16) {
        emitter_point_t p;
        memcpy(&p,points,16);
        if(p.frame>=frames) { pool.error=-EINVAL; return; }
        if(p.age>=0) {
            rect[0]=rect[4]+(p.frame%4)*32;
            rect[1]=rect[5]+(p.frame/4)*h;
            unsigned a=p.alpha<e[11] ? p.alpha : e[11];
            if(a && !pool.error) {
                if(ring) p.frame=4; /* one fixed cell, not a fifth animation frame */
                fountain_line(view,&p,flags==0x60000003,width,length,fountain_color(e+8,a),h);
                if(ring) p.frame=0;
            }
        }
        ++p.age;
        if(dotr_line_cell_due(p.age,e[47]) && ++p.frame==frames) p.frame=0;
        memcpy(points+13,&p.frame,1);
        memcpy(points+14,&p.age,2);
    }
    memcpy(e+16,rect,4);
}

void dotr_fountain_sparks(void *population,const void *view) {
    if(!pool.out || pool.error) return;
    if(!pool.fountain || pool.fountain==F489+1 || !population || !view) {
        pool.error=-EINVAL; return;
    }
    const bool wide=pool.fountain==F447+1;
    uint8_t *e=population,*points;
    uint32_t flags;
    float size,grow;
    int16_t clock[3];
    memcpy(&flags,e+4,4);
    memcpy(&size,e+12,4);
    memcpy(&points,e+64,4);
    memcpy(&grow,e+80,4);
    memcpy(clock,e+90,6);
    if(!points || flags!=(wide ? 0x48000003u : 0x70000003u) ||
       clock[0]!=(wide ? 64 : 128) || clock[1]!=8 ||
       (wide ? clock[2]!=16 : (clock[2]!=0 && clock[2]!=1))) {
        pool.error=-EINVAL; return;
    }
    /* Only B447 grows. The other two request an identity XYZ rotation. */
    if(!clock[2]) {
        clock[2]=1;
        memcpy(e+94,&clock[2],2);
    }
    float lens=SzView_GetScreenDistance(0)/800.f;
    for(int i=0;i<clock[0];++i,points+=16) {
        emitter_point_t p;
        memcpy(&p,points,16);
        if(p.frame>=8) { pool.error=-EINVAL; return; }
        if(i==clock[0]-1) {
            int16_t uv[2]={p.frame%4*32,p.frame/4*32};
            memcpy(e+48,uv,4);
        }
        unsigned a=p.alpha<e[11] ? p.alpha : e[11];
        if(a && p.age>=0 && !pool.error) {
            _Alignas(16) float v[4]={p.x,p.y,p.z,1};
            dotr_geom_transform_points(v,view,v,1);
            ripple_point_t c=ripple_project(v);
            if(fountain_visible(c)) {
                float half=20.f*((size/(v[3]/256.f))*lens);
                if(wide) half+=size*grow*p.age;
                if(half>0 && half<65536) {
                    ripple_point_t pos[4];
                    for(unsigned j=0;j<4;++j) {
                        pos[j].x=(uint16_t)(int)(c.x+(j&1 ? half : -half));
                        pos[j].y=(uint16_t)(int)(c.y+(j&2 ? half : -half));
                        pos[j].q=c.q;
                    }
                    fountain_quad(pos,v[3],p.frame+(wide ? 8 : 0),fountain_color(e+8,a),0);
                }
            }
        }
        ++p.age;
        if(!(p.age&(clock[2]-1))) p.frame=(p.frame+1)&7;
        memcpy(points+13,&p.frame,1);
        memcpy(points+14,&p.age,2);
    }
}

extern float RhMath_Cos(float angle);
extern float RhMath_Sin(float angle);

#include "battle_shower.inc"

void dotr_fountain_spot(const void *disc,const void *view) {
    if(!pool.out || pool.error) return;
    bool sorted=shower_member(pool.fountain-1);
    if(!pool.fountain || pool.fountain==F489+1 || !disc || !view || (!sorted && pool.count) || fountain.tint) {
        pool.error=-EINVAL; return;
    }
    const uint8_t *d=disc;
    uint32_t flags;
    float radius;
    int16_t count,height;
    memcpy(&flags,d,4);
    memcpy(&radius,d+8,4);
    memcpy(&count,d+12,2);
    memcpy(&height,d+14,2);
    if(flags!=(sorted ? 0u : 0x80000u) || count!=36 || height) { pool.error=-EINVAL; return; }
    if(!d[7]) return;
    uint32_t color=fountain_color(d+4,d[7]);
    if(!sorted) fountain.tint=color;
    float center=0,previous=0;
    /* Transform the centre and each rim point once. The authored final
     * point is explicit, not a second evaluation at two pi. */
    const float step=6.2831855f/36;
    for(int base=0;base<38;base+=8) {
        _Alignas(16) float batch[8][4];
        int n=base+8>38 ? 38-base : 8;
        for(int j=0;j<n;++j) {
            int i=base+j;
            float angle=step*(i-1);
            batch[j][0]=!i ? 0 : i==37 ? radius : radius*RhMath_Cos(angle);
            batch[j][1]=!i || i==37 ? 0 : radius*RhMath_Sin(angle);
            batch[j][2]=0;
        }
        dotr_geom_transform_points(batch,view,batch,n);
        for(int j=0;j<n;++j) {
            int k=base+j;
            ripple_point_t *p=fountain.points;
            p[k]=ripple_project(batch[j]);
            if(!sorted) continue;
            float depth=batch[j][3];
            if(!k) center=depth;
            if(k>=2 && p[0].q && p[k-1].q && p[k].q) {
                /* Keep the fan in the same depth buckets as the particles.
                 * Repeat the rim endpoint for the four-vertex sort record. */
                ripple_point_t tri[]={p[0],p[k-1],p[k],p[k]};
                unsigned before=pool.count;
                fountain_quad(tri,(center+previous+depth)/3.f,13,color,0);
                if(pool.count!=before) {
                    pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+4*before;
                    for(int l=1;l<4;++l) v[l].argb&=0xffffff;
                }
            }
            previous=depth;
        }
    }
}

/* Fixed-cell drifting billboards. Respawn can consume RNG and change
 * position on the same tick, even if the material is already invisible. */
void dotr_fountain_drift(void *population,const void *view) {
    if(!pool.out || pool.error) return;
    uint8_t *e=population;
    if(!e || !view) { pool.error=-EINVAL; return; }
    uint32_t flags;
    float size;
    int16_t rect[8], count;
    memcpy(&flags,e+4,4);
    memcpy(&size,e+12,4);
    memcpy(rect,e+32,sizeof(rect));
    memcpy(&count,e+0x130,2);
    bool narrow=pool.fountain==F057+1, front=flags==0x80007;
    int side=narrow ? 16 : 32;
    if(count!=16 || (narrow ? flags!=0x85 : (pool.fountain!=F416+1 || (!front && flags!=0x485))) ||
       rect[2]!=side || rect[3]!=side || rect[4]!=(narrow ? 240 : 0) || rect[5] ||
       rect[6]!=(narrow ? 256 : 128) || rect[7]!=(narrow ? 256 : 64)) {
        pool.error=-EINVAL;
        return;
    }
    dotr_billboard_shape_t shape;
    dotr_billboard_shape(&shape,side,side,size,0,DOTR_BB_AXIS,DOTR_BB_FIT);
    uint32_t color=fountain_color(e+8,e[11]);
    for(unsigned i=0;i<16;++i) {
        uint8_t *point=e+48+16*i;
        float xyz[3];
        if(!front) {
            memcpy(xyz,point,sizeof(xyz));
            for(unsigned k=0;k<3;++k) xyz[k]*=1.01f;
            memcpy(point,xyz,sizeof(xyz));
        }
        if(!dotr_effect_step_respawn(e,i)) { pool.error=-EINVAL; return; }
        int16_t age, uv[2];
        memcpy(&age,point+14,2);
        if(age<0 || !e[11] || pool.error) continue;
        memcpy(uv,e+32,sizeof(uv));
        int cell=narrow ? uv[1]/16 : uv[0]/32+4*(uv[1]/32);
        if((unsigned)cell>=8) { pool.error=-EINVAL; return; }
        memcpy(xyz,point,sizeof(xyz));
        dotr_billboard_corner_t q[4];
        if(dotr_billboard_project(&shape,xyz[0],xyz[1],xyz[2],view,q)!=15) continue;
        ripple_point_t p[4];
        float sum=0;
        for(unsigned j=0;j<4;++j) {
            sum+=q[j].w;
            p[j]=(ripple_point_t){.x=q[j].x,.y=q[j].y,.q=front ? 1.f : 1.f/q[j].w};
        }
        fountain_quad(p,front ? 0 : sum*0.25f,cell+(narrow ? 1 : front ? 0 : 8),color,0);
    }
}

/* The second B416 layer subtracts source times alpha. Invert, add,
 * invert at the same depth and coverage, never over the whole frame.
 * Reserve every pass before rewriting the unpublished sorted buffer. */
static int finish_hit(dotr_field_packet_buffer_t *out) {
    if(!pool.count) return 0;
    orbit_quad_t *q=(void *)pool.packets;
    orbit_order(q,pool.count);
    size_t packets=pool.count;
    for(unsigned i=0;i<pool.count;++i)
        if(q[i].v[1].oargb>=8) packets+=2;
    size_t bytes=packets*(sizeof(*q)+sizeof(pvr_poly_hdr_t));
    if(bytes>out->capacity-out->bytes) return -ENOSPC;
    uint8_t *end=(uint8_t *)q+bytes;
    for(unsigned i=pool.count;i--;) {
        unsigned kind=q[i].v[1].oargb;
        orbit_quad_t sprite=q[i];
        for(unsigned j=0;j<4;++j) sprite.v[j].oargb=0;
        uint32_t color=sprite.v[0].argb;
        unsigned passes=kind<8 ? 1 : 3;
        for(unsigned pass=0;pass<passes;++pass) {
            bool invert=pass!=passes/2;
            const pvr_poly_hdr_t *h=invert ? &fountain.disc : &fountain.cells[kind];
            for(unsigned j=0;j<4;++j) sprite.v[j].argb=invert ? UINT32_MAX : color;
            end-=sizeof(sprite)+sizeof(*h);
            memcpy(end,h,sizeof(*h));
            memcpy(end+sizeof(*h),&sprite,sizeof(sprite));
        }
    }
    out->bytes+=bytes;
    return 0;
}

static int finish_fountain(dotr_field_packet_buffer_t *out) {
    if(pool.fountain==F416+1) return finish_hit(out);
    /* The disc was submitted first at key zero, hence follows every
     * particle in reverse insertion order. Publish only the whole span. */
    dotr_field_packet_buffer_t span=*out;
    const pvr_poly_hdr_t *materials[16];
    for(unsigned i=0;i<16;++i) materials[i]=&fountain.cells[i];
    if(shower_member(pool.fountain-1)) materials[13]=&fountain.disc;
    int rc=finish_radix_quads(&span,materials);
    if(rc) return rc;
    const ripple_point_t *p=fountain.points;
    if(fountain.tint && p[0].q) {
        bool header=false;
        for(unsigned i=36;i;--i) {
            if(!p[i].q || !p[i+1].q ||
               !sh4der_tri_area_px_ok(p[0].x,p[0].y,p[i].x,p[i].y,p[i+1].x,p[i+1].y,1.f)) continue;
            size_t bytes=3*sizeof(pvr_vertex_t)+(header ? 0 : sizeof(fountain.disc));
            if(bytes>span.capacity-span.bytes) return -ENOSPC;
            uint8_t *next=(uint8_t *)span.packets+span.bytes;
            if(!header) {
                memcpy(next,&fountain.disc,sizeof(fountain.disc));
                next+=sizeof(fountain.disc);
                header=true;
            }
            pvr_vertex_t *v=(void *)next;
            for(unsigned j=0;j<3;++j) {
                ripple_point_t point=p[j ? i+j-1 : 0];
                v[j]=(pvr_vertex_t){.flags=j==2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                    .x=point.x/16.f-pool.x,.y=point.y/16.f-pool.y,.z=1.f,
                    .argb=j ? fountain.tint&0xffffff : fountain.tint};
            }
            span.bytes+=bytes;
        }
    }
    out->bytes=span.bytes;
    return 0;
}
