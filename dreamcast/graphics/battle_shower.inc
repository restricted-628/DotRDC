/* Shared by B103/B244/B274/B419. Only the live line, band and
 * (where distinct) trail sheets need to be acquired on selection. */
static const dotr_model_extent_t shower_ranges[]={
    {0,16384,16384,{
        0xc2,0x0a,0x98,0x7a,0x9d,0xa1,0x0b,0x3f,0x1d,0x9a,0x7e,0xe0,0xaf,0xee,0x37,0xaa,
        0xdf,0x89,0x9f,0x9e,0x27,0x1e,0x78,0xcc,0xa0,0x42,0x9e,0x9c,0x84,0xdd,0x18,0x6c}},
    {16384,16384,16384,{
        0x05,0x20,0x5f,0xc0,0x9a,0x7e,0x66,0x39,0xc4,0x2a,0x17,0x9c,0x5f,0x31,0xe2,0x59,
        0x5c,0xca,0x85,0x21,0x5e,0x34,0x28,0x61,0xd8,0xe6,0x72,0xf9,0xb6,0x00,0x04,0xc5}},
    {32768,16384,16384,{
        0x2c,0xe8,0x33,0xc1,0x8e,0xd1,0xf6,0x11,0x34,0x33,0x2f,0x00,0x0b,0xb4,0x11,0xe6,
        0x22,0xe1,0xce,0xa3,0xb2,0xfe,0x49,0xde,0x2a,0x7e,0x10,0x7d,0x7d,0x96,0x14,0x53}},
    {49152,32768,32768,{
        0x22,0x74,0xe7,0xf5,0x88,0x69,0x1d,0xea,0x4a,0x06,0x86,0x61,0x70,0xfd,0xfa,0xbd,
        0xed,0x5d,0xfa,0x14,0x02,0x52,0x3b,0xbb,0x90,0xe1,0x8a,0x6a,0x1f,0x67,0xd7,0xdf}},
    {81920,32768,32768,{
        0x43,0x52,0x3c,0x35,0xa4,0xe5,0x21,0x1d,0x39,0x07,0x7e,0x7b,0x6f,0x84,0x61,0x16,
        0x14,0xba,0x96,0xbd,0xe8,0x84,0x3f,0xba,0x25,0x96,0xae,0x82,0x4a,0x02,0x85,0x26}},
    {114688,8192,8192,{
        0xa8,0x08,0xb2,0xd9,0x22,0xd3,0xab,0x45,0xe2,0x3a,0x6d,0x95,0x17,0x07,0xaf,0x95,
        0xe9,0xb8,0x26,0xc3,0xb0,0xc0,0xed,0xd7,0xe8,0x5b,0x8c,0x08,0xff,0x87,0x2f,0x71}},
    {122880,8192,8192,{
        0x23,0x98,0x80,0x42,0xfd,0x26,0x68,0x14,0x2e,0xab,0x8e,0xf4,0x50,0x99,0x6d,0x91,
        0xd0,0xd3,0xc1,0xdc,0x9b,0x9c,0x42,0x49,0xea,0x1d,0x20,0x0c,0x9b,0x06,0x3a,0x46}},
};

static int prepare_shower(unsigned index) {
    unsigned variant=index==F103 ? 0 : index==F274 ? 1 : 2;
    const unsigned parts[]={variant,variant ? 4 : 3,5+variant};
    for(unsigned i=0;i<(variant==2 ? 2u : 3u);++i) {
        unsigned part=parts[i],slot=9+part;
        pvr_txr_surface_t *s=&fountain.sheet[slot];
        if(!fountain.loaded[slot]) {
            if(!s->vram && pvr_txr_surface_alloc(s,i==2 ? 64 : 128,i==1 ? 128 : 64,
                    i==1 ? PVR_TXR_SURFACE_ARGB4444 : PVR_TXR_SURFACE_ARGB1555,
                    PVR_TXR_SURFACE_TWIDDLED,false)<0) return errno ? -errno : -ENOMEM;
            int rc=dotr_ready_texture_step(&fountain.reader,"/cd/UI/BATSHOW.PVR",131072,
                                           &shower_ranges[part],s,0);
            if(rc) return rc;
            fountain.loaded[slot]=true;
        }
        fountain.prepared=0;
        uint32_t fmt=pvr_txr_surface_pvr_format(s);
        if(fmt==UINT32_MAX) return -EBADMSG;
        unsigned side=i ? 64 : 32, cols=i ? 2 : 4, start=i==0 ? 0 : i==1 ? 8 : 12;
        for(unsigned j=0;j<(i==2 ? 1 : 2*cols);++j) {
            pvr_txr_surface_t cell=*s;
            unsigned block=(j%cols)*2+j/cols;
            cell.vram=(uint8_t *)s->vram+block*side*side*2;
            int rc=compile_material(&fountain.cells[start+j],&cell,fmt,side,side,true);
            if(rc) return rc;
        }
    }
    if(variant==2) fountain.cells[12]=fountain.cells[3];
    return 0;
}

void dotr_fountain_flash(const void *bgra) {
    if(!pool.out || pool.error) return;
    if(!shower_member(pool.fountain-1) || !bgra) { pool.error=-EINVAL; return; }
    const uint8_t *c=bgra;
    const ripple_point_t screen[]={{0x6000,0x7000,1},{0xa000,0x7000,1},
                                   {0x6000,0x9000,1},{0xa000,0x9000,1}};
    if(c[3]) fountain_quad(screen,0,13,fountain_color(c,c[3]),0);
}

static void shower_sprite(float corners[4][4],const void *view,unsigned cell,uint32_t color) {
    dotr_geom_transform_points(corners,view,corners,4);
    ripple_point_t p[4];
    float depth=0;
    for(unsigned i=0;i<4;++i) {
        p[i]=ripple_project(corners[i]);
        if(!p[i].q) return; /* No line-emitter screen clip on a billboard. */
        /* The original trail wrote corner 3 over depth[1]. Accumulate
         * each transformed W once, with no uninitialized fourth lane. */
        depth+=corners[i][3];
    }
    fountain_quad(p,depth*0.25f,cell,color,0);
}

void dotr_fountain_band(void *animation,void *particle,const void *view) {
    if(!pool.out || pool.error) return;
    if(!shower_member(pool.fountain-1) || !animation || !particle || !view) {
        pool.error=-EINVAL; return;
    }
    uint8_t *s=animation,*p=particle;
    int16_t rect[8];
    uint32_t flags;
    memcpy(&flags,s+56,4);
    memcpy(rect,s,sizeof(rect));
    if(flags!=3 || rect[2]!=64 || rect[3]!=64 || rect[4] || rect[5] ||
       rect[6]!=128 || rect[7]!=128 || !dotr_effect_step_cell(s)) {
        pool.error=-EINVAL; return;
    }
    memcpy(rect,s,4);
    if((rect[0]&~64) || (rect[1]&~64)) { pool.error=-EINVAL; return; }
    if(!s[55]) return;
    float size,scale,center[3];
    memcpy(&size,s+48,4);
    memcpy(&scale,p+8,4);
    memcpy(center,p+16,12);
    float r=size*scale;
    _Alignas(16) float corners[4][4];
    for(unsigned i=0;i<4;++i) {
        corners[i][0]=center[0]+((i&1) ? r : -r);
        corners[i][1]=center[1]+((i&2) ? -r : r);
        corners[i][2]=center[2];
    }
    shower_sprite(corners,view,8+rect[0]/64+rect[1]/32,fountain_color(s+52,s[55]));
}

extern void Ex3d_GetLookMatrix(void *out);
extern int func_0019A5C8(void);

void dotr_fountain_trail(void *trail,void *points,const void *view) {
    if(!pool.out || pool.error) return;
    if(!shower_member(pool.fountain-1) || !trail || !points || !view) {
        pool.error=-EINVAL; return;
    }
    const uint8_t *o=trail;
    uint8_t *data=points;
    int16_t rect[8],state[4];
    float size,grow;
    uint32_t flags;
    memcpy(&flags,o+8,4);
    memcpy(&size,o+12,4);
    memcpy(rect,o+16,sizeof(rect));
    memcpy(&grow,o+48,4);
    memcpy(state,o+56,sizeof(state));
    bool wide=pool.fountain==F103+1 || pool.fountain==F274+1;
    if(flags!=0x8003 || rect[2]!=(wide ? 64 : 32) || rect[3]!=rect[2] ||
       rect[4]!=(wide ? 156 : 96) || rect[5] || state[0]!=24 || state[1]<0 ||
       state[1]>state[0] || state[2]!=1 || state[3]!=0) { pool.error=-EINVAL; return; }
    if(!state[1]) return;
    _Alignas(16) float look[16],basis[4][4]={{-size,size,0,1},{size,size,0,1},
                                            {-size,-size,0,1},{size,-size,0,1}};
    Ex3d_GetLookMatrix(look);
    dotr_geom_transform_points(basis,look,basis,4);
    for(int i=0;i<state[1];++i,data+=16) {
        emitter_point_t p;
        memcpy(&p,data,16);
        /* One frame, zero period. The age-zero wrap jitters X before
         * projection, even when growth still makes the quad invisible. */
        if(!p.age) {
            p.frame=0;
            p.x+=func_0019A5C8()%4-2;
        }
        float scale=grow*p.age;
        ++p.age;
        memcpy(data,&p,16);
        if(!scale || !p.alpha || pool.error) continue;
        _Alignas(16) float corners[4][4];
        for(unsigned j=0;j<4;++j) {
            corners[j][0]=basis[j][0]*scale+p.x;
            corners[j][1]=basis[j][1]*scale+p.y;
            corners[j][2]=basis[j][2]*scale+p.z;
        }
        shower_sprite(corners,view,12,fountain_color(o+4,p.alpha));
    }
}
