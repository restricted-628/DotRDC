/* Exercise the shared B and C recipes against the production packet and material owners.
 * Only the media, display and leased-card endpoints are controlled. */
#define DOTR_BATTLE_FLARE_OWNER 1
#include "../graphics/ready_texture_read.h"
volatile unsigned cases,failures,bad_line,reads,allocs,releases;
#define CHECK(x) do { ++cases; if(!(x)) { ++failures; if(!bad_line) bad_line=__LINE__; } } while(0)

static int cold(dotr_vram_read_t *r,const char *path,size_t bytes,const dotr_model_extent_t *e,
                pvr_txr_surface_t *s,size_t off) {
    CHECK(s->vram && e->offset+e->stored_bytes<=bytes && off+e->logical_bytes<=s->byte_size);
    CHECK(e->logical_bytes<=32768 && (!strcmp(path,"/cd/UI/CEFFECT.PVR") ||
          !strcmp(path,"/cd/UI/BATMESH.PVR")));
    if(++reads&1) { r->request=(void *)1; return -EAGAIN; }
    r->request=NULL;
    return 0;
}
#define dotr_ready_texture_step cold
#include "../graphics/battle_pool.c"
static unsigned compiled;
static uint8_t texture[512][32] __attribute__((aligned(32)));
static uint8_t storage[65536] __attribute__((aligned(32)));
static float camera[4][4]={{128,0,0,0},{0,128,0,0},{0,0,0,0},{262144,262144,1280,128}};
void RhView_GetWorldScreenMatrix(void *p) { memcpy(p,camera,64); }
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); }
int dotr_vram_read_poll(dotr_vram_read_t *r,dotr_vram_verify_t v) {
    (void)v; r->request=NULL;return -ECANCELED;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) { CHECK(s->vram); ++releases; }
int pvr_txr_surface_alloc(pvr_txr_surface_t *s,uint32_t w,uint32_t h,pvr_txr_surface_format_t fmt,
                          pvr_txr_surface_layout_t layout,bool mip) {
    if(layout==PVR_TXR_SURFACE_STRIDE) {
        CHECK(w==640 && h==512 && fmt==PVR_TXR_SURFACE_RGB565 && !mip);
        s->vram=texture[255];
        return 0;
    }
    if(allocs>=sizeof texture/sizeof texture[0]-3) {
        CHECK(0);
        return -1;
    }
    CHECK(w && h && !mip && (layout==PVR_TXR_SURFACE_TWIDDLED || layout==PVR_TXR_SURFACE_VQ));
    CHECK(fmt==PVR_TXR_SURFACE_ARGB1555 || fmt==PVR_TXR_SURFACE_ARGB4444);
    s->vram=texture[allocs++];
    s->byte_size=layout==PVR_TXR_SURFACE_VQ ? 2048+w*h/4 : w*h*2;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->vram);return PVR_TXRFMT_ARGB1555;
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,pvr_ptr_t ptr,pvr_filter_mode_t f) {
    (void)fmt;(void)f;
    CHECK(w && h && ptr);
    pvr_poly_cxt_col(c,list);
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    ++compiled;
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0x80,sizeof(*h));
}
int dotr_duel_capture_card_material(const void *source,const void *node,dotr_duel_card_material_t *out) {
    (void)source;(void)node;
    *out=(dotr_duel_card_material_t){.large=true};
    return 0;
}
static dotr_duel_effect_cards_t cards;
static dotr_field_packet_buffer_t out={storage,sizeof storage,0};
static void prepare(unsigned card) {
    unsigned mask=dotr_c_scene_mask(card);
    CHECK(mask && mask==dotr_battle_pool_mask(card));
    int status;
    while((status=prepare_c_scene(1,mask))==-EAGAIN) {
        CHECK(prepare_c_scene(2,mask)==-ESTALE);
        CHECK(prepare_c_scene(1,dotr_c_scene_mask(610))==-EBUSY);
        CHECK(dotr_c_scene_begin(&out,0,0,card,&cards)==-ESTALE);
    }
    CHECK(!status && !(c_surfaces(card)&~scene.ready));
    unsigned old=reads;
    CHECK(!prepare_c_scene(1,mask) && reads==old);
}
static void run(unsigned card) {
    prepare(card);
    out.bytes=32;
    CHECK(!dotr_c_scene_begin(&out,2048,2048,card,&cards));
    CHECK(dotr_c_scene_begin(&out,2048,2048,card,&cards)==-EBUSY);
    CHECK(prepare_c_scene(1,dotr_c_scene_mask(card))==-EBUSY);
    if(card!=610) {
        float pts[4][4]={{-1,1},{1,1},{-1,-1},{1,-1}};
        uint8_t p[112] __attribute__((aligned(8)))={0};
        dotr_mesh_quad(p);
        float z=0;
        CHECK(dotr_mesh_project(pts,NULL,p,&z) && z==128);
        for(unsigned k=0;k<4;++k) memset(p+16+k*24,128,4);
        for(unsigned i=1;i<24;++i) {
            if(!(c_surfaces(card)&(1u<<i))) continue;
            dotr_mesh_surface(p,i,1);
            dotr_c_scene_emit(p,80);
            dotr_c_scene_emit(p,80);
        }
        unsigned count=__builtin_popcount(c_surfaces(card));
        CHECK(pool.count==2*count && scene.material_count==count);
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(out.bytes==32+count*288);
        const pvr_vertex_t *q=(void *)(storage+64);
        CHECK(q->argb==0xffffffff && q->x==-1 && q->y==1 && q->z==1.f/128);
        CHECK(!q[0].oargb && !q[1].oargb && q[3].flags==PVR_CMD_VERTEX_EOL);
    } else {
        static float rows[24][16][3];
        for(unsigned i=0;i<24;++i) rows[i][0][1]=i*16;
        dotr_practice_c610_raster(NULL,&cards,(float *)camera,rows,128,0);
        const float pt[4][4]={{-128,184},{128,184},{128,-184},{-128,-184}};
        const pvr_vertex_t first=*(pvr_vertex_t *)(storage+64);
        dotr_practice_c610_frame((float *)camera,pt,255);
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(cards.fragments && cards.count==1 && cards.offset==32+544 && out.bytes==64+23*128+544);
        CHECK(!memcmp(storage+cards.offset+32,&first,sizeof first));
        const pvr_vertex_t *border=(void *)(storage+64);
        CHECK(border[0].argb==0xff000000 && border[2].argb==0xff803060);
        memset(&cards,0,sizeof cards);
    }
}
static void tiny_strips(void) {
    prepare(17);
    unsigned id=__builtin_ctz(c_surfaces(17));
    pvr_ptr_t saved=scene.view[id].vram;
    unsigned start=compiled;
    for(unsigned n=0;n<3;n++) {
        out.bytes=0;
        if(n==2) scene.view[id].vram=texture[23];
        CHECK(!dotr_c_scene_begin(&out,2048,2048,17,&cards));
        uint8_t buf[116] __attribute__((aligned(8)))={0};
        uint8_t *p=buf+2*n;
        dotr_mesh_quad(p);
        dotr_mesh_surface(p,id,1);
        float pts[4][4]={{0},{0},{0},{0}};
        CHECK(dotr_mesh_project(pts,NULL,p,NULL));
        dotr_c_scene_emit(p,50);
        CHECK(!pool.count && !pool.error);
        pts[2][0]=pts[3][1]=1.f/16;
        CHECK(dotr_mesh_project(pts,NULL,p,NULL));
        dotr_c_scene_emit(p,50);
        CHECK(pool.count==1 && !dotr_battle_pool_finish(0) && out.bytes==160);
        CHECK(compiled==start+1+(n==2));
    }
    scene.view[id].vram=saved;
}

static void packet_order(void) {
    pvr_poly_hdr_t hdr[2];
    const pvr_poly_hdr_t *palette[]={hdr,hdr+1};
    memset(hdr,0x91,32);
    memset(hdr+1,0xd2,32);
    /* Compare both the reversal and radix paths to the small stable
     * insertion sorter. Exercise odd lengths and overlapping expansion. */
    for(unsigned pattern=0;pattern<4;pattern++) {
        enum { N=37 };
        uint16_t key[N],index[N];
        orbit_quad_t *q=(void *)storage;
        memset(storage,0,sizeof storage);
        for(unsigned i=0;i<N;i++) {
            key[i]=pattern==0 ? 1 : pattern==1 ? i/3 : pattern==2 ? N-i : (i*7)%11;
            q[i].v[0].oargb=key[i];
            q[i].v[1].oargb=i/5%2;
            for(unsigned j=0;j<4;j++) q[i].v[j].argb=4*i+j;
        }
        dotr_effect_order(key,N,index);
        out.bytes=0;
        CHECK(!effect_quad_finish(&out,q,N,palette));
        unsigned off=0,prior=2;
        for(unsigned i=0;i<N;i++) {
            unsigned id=index[i],kind=id/5%2;
            if(prior!=kind) {
                CHECK(!memcmp(storage+off,palette[kind],32));
                off+=32;
                prior=kind;
            }
            const pvr_vertex_t *v=(void *)(storage+off);
            for(unsigned j=0;j<4;j++)
                CHECK(v[j].argb==4*id+j && !v[j].oargb);
            off+=128;
        }
        CHECK(off==out.bytes);
    }
}

static void feedback(void) {
    prepare(63);
    out.bytes=0;
    CHECK(!dotr_c_scene_begin(&out,0,0,63,&cards));
    uint8_t p[56] __attribute__((aligned(8)))={0};
    dotr_mesh_begin(p,DOTR_MESH_HISTORY);
    memset(p+16,128,4);
    float rect[4]={3.f/1024,3.f/512,637.f/1024,445.f/512};
    memcpy(p+24,rect,8);
    memcpy(p+40,rect+2,8);
    dotr_c_scene_emit(p,0);
    CHECK(!dotr_battle_pool_finish(0) && !out.bytes);
    CHECK(dotr_c_scene_history(rect)==0xffffffff && rect[0]==3 && rect[1]==3 && rect[2]==637 && rect[3]==445);
}
static void scatter(void) {
    static float points[368][3];
    uint8_t alpha[368];
    memset(alpha,128,sizeof alpha);
    prepare(602);
    out.bytes=0;
    out.capacity=32+368*128;
    for(int i=0;i<2;++i) {
        CHECK(!dotr_c_scene_begin(&out,0,0,602,&cards));
        dotr_practice_c602_scatter(NULL,&cards,(float *)camera,points,alpha,8.f,0);
        if(!i) {
            CHECK(!dotr_battle_pool_finish(0) && out.bytes==out.capacity && cards.fragments);
            memset(&cards,0,sizeof cards);
            out.bytes=0;
            --out.capacity;
        } else CHECK(dotr_battle_pool_finish(0)==-ENOSPC && !out.bytes && !cards.count);
    }
}
static int test_actor(void *ptr,int unit,unsigned filter,dotr_battle_crop_t *crop) {
    CHECK(unit==0x101 && filter==1);
    if(ptr) *crop=(dotr_battle_crop_t){ptr,20,36,40,40,.mask=ptr};
    return 0;
}

static void *post_rect(void *unused) {
    CHECK(!unused);
    uint32_t p[10]={0};
    dotr_mesh_begin(p,DOTR_MESH_RECT);
    p[4]=0x80808080u;
    p[6]=0x82808200u;
    p[7]=p[9]=0xfffff8;
    p[8]=0x83808300u;
    dotr_b_mesh_emit(p,0);
    return NULL;
}

static void test_shot(void) {
    pvr_txr_surface_t image={.vram=texture[510],.width=64,.height=64};
    dotr_mesh_t m={.layout=DOTR_MESH_LIT_TRI};
    CHECK(!dotr_battle_shot_bind(test_actor,&image));
    CHECK(dotr_battle_shot_bind(test_actor,&image)==-EBUSY);
    dotr_b_mesh_shot(&m,0x101,1);
    CHECK(m.surface==DOTR_MESH_ACTOR && m.filter==1 && !pool.error);
    int k=c_material(&m,true);
    CHECK(k>=0);
    pvr_vertex_t box[2]={
        {.x=100,.y=0,.u=100.f/1024,.v=0},
        {.x=0,.y=100,.u=0,.v=100.f/512}};
    CHECK(shot_sprite(box));
    CHECK(box[0].x==60 && box[0].y==20 && box[1].x==20 && box[1].y==60);
    CHECK(box[0].u==39.5f/64 && box[1].u==.5f/64 && box[1].v==39.5f/64);
    box[0].u=box[1].u=0;
    CHECK(!shot_sprite(box));
    pvr_vertex_t v[3]={
        {.x=0,.y=0,.z=1,.argb=0xffffffff},
        {.x=100,.y=0,.z=1,.argb=0xffff00ff,.u=100.f/1024},
        {.x=0,.y=100,.z=1,.argb=0xff00ff00,.v=100.f/512}};
    shot_triangle(v,7,k);
    CHECK(!pool.error && pool.count==3);
    for(unsigned i=0;i<pool.count;++i) {
        pvr_vertex_t *q=((orbit_quad_t*)pool.packets)[i].v;
        CHECK(q[0].oargb==7 && q[1].oargb==(unsigned)k);
        for(unsigned j=0;j<4;++j) {
            CHECK(q[j].x>=19.99f && q[j].x<=60.01f && q[j].y>=19.99f && q[j].y<=60.01f);
            CHECK(q[j].u>=.5f/64 && q[j].u<=39.5f/64 && q[j].v>=.5f/64 && q[j].v<=39.5f/64);
        }
    }
    /* A triangle on the inclusive crop edges needs no clipping. */
    pvr_vertex_t inner[3]={
        {.x=20,.y=20,.z=1,.u=20.f/1024,.v=20.f/512},
        {.x=60,.y=20,.z=1,.u=60.f/1024,.v=20.f/512},
        {.x=20,.y=60,.z=1,.u=20.f/1024,.v=60.f/512}};
    shot_triangle(inner,7,k);
    CHECK(!pool.error && pool.count==4);
    pvr_vertex_t *bound=((orbit_quad_t *)pool.packets)[3].v;
    CHECK(bound[0].u==.5f/64 && bound[1].u==39.5f/64 && bound[2].v==39.5f/64);
    pool.count=3;
    inner[1].x=20;
    shot_triangle(inner,7,k);
    CHECK(!pool.error && pool.count==3);
    inner[1].x=60;
    for(unsigned i=0;i<3;++i) inner[i].u=61.f/1024;
    shot_triangle(inner,7,k);
    CHECK(!pool.error && pool.count==3);
    dotr_b_mesh_group_at(0,47);
    CHECK(((orbit_quad_t*)pool.packets)[0].v[0].oargb==47);
    CHECK(((orbit_quad_t*)pool.packets)[2].v[0].oargb==47);
    m.blend=DOTR_MESH_OVER;
    shot_composite(&m,0);
    CHECK(!pool.error && pool.count==6);
    orbit_quad_t *q=(void *)pool.packets;
    for(unsigned i=0;i<6;i+=2) {
        CHECK(q[i].v[1].oargb!=(unsigned)k && q[i+1].v[1].oargb==(unsigned)k);
        CHECK(q[i].v[0].oargb==47 && q[i+1].v[0].oargb==47);
        CHECK(q[i].v[0].argb==0xffffffffu && q[i].v[0].x==q[i+1].v[0].x);
    }
    static _Alignas(32) uint8_t post[160];
    size_t bytes=0;
    actor_crop.post=post;
    actor_crop.post_capacity=sizeof post;
    actor_crop.post_bytes=&bytes;
    dotr_b_mesh_post(post_rect);
    CHECK(!pool.error && bytes==sizeof post && pool.count==6);
    CHECK(((pvr_poly_hdr_t *)post)->m1.depth_cmp==PVR_DEPTHCMP_LEQUAL);
    pvr_vertex_t *r=(void *)(post+32);
    CHECK(r->x==12 && r->y==4 && r->z==0x1p-25f && !r->oargb);
    image.vram=texture[509];
    dotr_b_mesh_shot(&m,0x101,1);
    m.blend=DOTR_MESH_ADD;
    int other=c_material(&m,true);
    CHECK(other>=0 && other!=k && scene.samplers[k].address==texture[510]);
    size_t capacity=out.capacity;
    out.capacity=pool.count*DOTR_EFFECT_QUAD_BYTES;
    shot_triangle(v,7,k);
    CHECK(pool.error==-ENOSPC);
    out.capacity=capacity;
    CHECK(!dotr_battle_shot_bind(NULL,NULL));
    CHECK(dotr_battle_pool_finish(0)==-ENOSPC && !out.bytes);
}

static void run_b_mesh(const b_recipe_t *r) {
    unsigned selector=(1u<<16)|r->id,mask=dotr_b_mesh_mask(selector);
    CHECK(mask && mask==dotr_battle_pool_mask(selector) && !dotr_b_mesh_mask(r->id));
    int rc;
    CHECK(mask!=dotr_c_scene_mask(21));
    unsigned code=(mask>>12)&1023u;
    CHECK((code>=960 ? code-110u : code)==r->id);
    while((rc=prepare_b_mesh(1,selector))==-EAGAIN) {
        CHECK(prepare_b_mesh(2,selector)==-ESTALE);
        CHECK(prepare_c_scene(1,dotr_c_scene_mask(610))==-EBUSY);
        CHECK(dotr_c_scene_begin(&out,0,0,selector,&cards)==-ESTALE);
    }
    CHECK(!rc && scene.recipe==r);
    unsigned old=reads;
    CHECK(!prepare_b_mesh(1,selector) && reads==old);
    out.bytes=0;
    out.capacity=sizeof storage;
    CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
    if(r->id==9) {
        test_shot();
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
    }
    if(r->id==10) {
        dotr_battle_feedback_t held={0};
        dotr_mesh_t m={.layout=DOTR_MESH_LIT,.surface=DOTR_MESH_DISPLAY,.filter=1};
        CHECK(c_material(&m,true)==-ESTALE);
        CHECK(!dotr_battle_feedback_bind(&held));
        CHECK(dotr_battle_feedback_bind(&held)==-EBUSY);
        int material=c_material(&m,true);
        CHECK(material>=0 && held.image.vram==texture[255]);
        CHECK(c_material(&m,true)==material);
        CHECK(!dotr_battle_feedback_bind(NULL));
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
    }
    if(r->id==62 || r->id==535) {
        float region[4];
        unsigned char value=r->id==62 ? 128 : 160, alpha=r->id==62 ? 80 : 64;
        dotr_b_previous_frame((unsigned char[]){value,value,value,alpha});
        CHECK(!dotr_battle_pool_finish(0) && !out.bytes);
        CHECK(dotr_c_scene_history(region)==((unsigned)alpha*2u<<24 | 0xffffffu));
        CHECK(!region[0] && !region[1] && region[2]==640 && region[3]==448);
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
        CHECK(!dotr_c_scene_history(region));
    }
    float a[4]={-1,1},b[4]={1,1},c[4]={-1,-1},d[4]={1,-1};
    _Alignas(8) uint8_t p[112]={0};
    memset(p+16,128,4);
    dotr_mesh_begin(p,DOTR_MESH_SPRITE);
    CHECK(dotr_b_mesh_pair(a,d,camera,p,NULL));
    uint32_t front=0x3cfffff8;
    memcpy(p+36,&front,4);
    memcpy(p+52,&front,4);
    for(unsigned i=1;i<=24;++i) {
        if(i<=8 ? !r->slots[i-1] : !(r->common&(1u<<(i-9)))) continue;
        dotr_mesh_surface(p,i,1);
        dotr_b_mesh_emit(p,80);
    }
    CHECK((pool.count || (!r->common && !r->slots[0])) && !pool.error);
    if(pool.count) CHECK(((pvr_vertex_t *)pool.packets)[3].z==0xfffff8*0x1p-24f);
    dotr_mesh_begin(p,DOTR_MESH_TRI);
    CHECK(dotr_b_mesh_corners(a,b,c,NULL,camera,p,NULL));
    dotr_b_mesh_emit(p,30);
    CHECK(!dotr_battle_pool_finish(0) && out.bytes);
    if(r->id==271 || r->id==846) {
        out.bytes=0;
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
        dotr_mesh_begin(p,DOTR_MESH_RECT);
        dotr_mesh_blend(p,DOTR_MESH_DIFFERENCE);
        p[16]=128; p[17]=p[18]=0; p[19]=64;
        CHECK(dotr_b_mesh_point(a,camera,p+24,NULL));
        CHECK(dotr_b_mesh_point(d,camera,p+32,NULL));
        unsigned first=dotr_b_mesh_group_begin();
        dotr_b_mesh_emit(p,0);
        if(r->id==271) dotr_b_mesh_group_back(first);
        else dotr_b_mesh_group_end(first);
        pvr_vertex_t *v=(void *)pool.packets;
        CHECK(!pool.error && pool.count==2);
        CHECK(v[0].argb==0xffffffffu && v[4].argb==0x80bfffffu);
        CHECK(v[0].oargb==v[4].oargb && v[0].oargb==(r->id==271 ? DOTR_EFFECT_LAST_OT_KEY : 0));
        CHECK(!dotr_battle_pool_finish(0) && out.bytes);
    }
    if(r->id==49 || r->id==140 || r->id==147 || r->id==154 || r->id==637) {
        out.bytes=0;
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
        for(unsigned i=0;i<4;i++) {
            p[16]=10+i;
            dotr_b_mesh_emit(p,0);
        }
        dotr_b_mesh_group_end(dotr_b_mesh_group_begin());
        dotr_b_mesh_group_end(1);
        CHECK(!dotr_battle_pool_finish(0));
        CHECK(out.bytes==32+4*128);
        const pvr_vertex_t *v=(void *)((uint8_t *)out.packets+32);
        for(unsigned i=0;i<4;i++) CHECK(((v[4*i].argb>>16)&255)==10+(i+1)%4);
    }
    if(r->slots[5] && !r->slots[4]) {
        const int rect[6]={4,0x20f,160,176,64,128};
        float z[4]={1,2,4,8};
        dotr_mesh_begin(p,DOTR_MESH_LIT);
        dotr_b_mesh_wave(p,rect,r->id==128 ? 3 : 7,32,z);
        CHECK(!pool.error && ((dotr_mesh_t *)p)->surface==6);
        CHECK(mesh_float(mesh_word(p+24+24))==1.f);
        CHECK(mesh_float(mesh_word(p+28+72))*8.f==127.5f/128);
    }
    if(r->id==55) {
        out.bytes=0;
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
        for(int j=0;j<2;j++) {
            dotr_mesh_begin(p,j ? DOTR_MESH_SEGMENT : DOTR_MESH_LINE);
            memset(p+16,128,4);
            memset(p+32,64,4);
            CHECK(dotr_b_mesh_point(a,camera,p+24,NULL));
            CHECK(dotr_b_mesh_point(d,camera,p+(j ? 32 : 40),NULL));
            dotr_b_mesh_emit(p,10);
            CHECK(pool.count==(unsigned)j+1 && !pool.error);
            pvr_vertex_t *v=(pvr_vertex_t *)pool.packets+4*j;
            CHECK((v[0].argb==v[1].argb)==j);
            CHECK(v[3].flags==PVR_CMD_VERTEX_EOL);
        }
        CHECK(!dotr_battle_pool_finish(0) && out.bytes);
    }
    if(r->slots[6]) {
        float sector[4][4]={{-1,1},{1,1},{-1,-1},{1,-1}};
        out.bytes=0;
        CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
        dotr_mesh_begin(p,DOTR_MESH_LIT);
        dotr_mesh_surface(p,7,1);
        dotr_b_mesh_wrap(p,2);
        int magic=r->id==193 || r->id==749;
        dotr_b_mesh_ring(p,sector,camera,magic,63,magic ? 0 : 10,magic);
        CHECK(!pool.error && pool.count==(magic ? 1u : 11u));
        CHECK(((pvr_vertex_t *)pool.packets)[1].u==(magic ? .5f : 4.f));
        CHECK(!dotr_battle_pool_finish(0) && out.bytes);
    }
    out.bytes=0;
    CHECK(!dotr_c_scene_begin(&out,2048,2048,selector,&cards));
    dotr_mesh_quad(p);
    CHECK(dotr_b_mesh_corners(a,b,c,d,camera,p,NULL));
    dotr_mesh_surface(p,25,1);
    dotr_b_mesh_emit(p,0);
    CHECK(dotr_battle_pool_finish(0)==-ESTALE && !out.bytes);
}
__attribute__((noinline)) int c_scene_result(void) { return failures!=0; }
static void sprite_frames(void) {
    static const unsigned widths[]={128,64,128,256,128,128,32,128,128,64};
    static const unsigned heights[]={64,128,128,64,64,128,128,64,128,64};
    static const unsigned counts[]={8,8,16,8,2,4,1,1,1,1};
    unsigned center[2]={0,0xa5000000u};
    float xyz[4]={0},w;
    CHECK(dotr_b_mesh_point(xyz,NULL,center,&w) && center[0]==0x80008000 && center[1]==0xa500000au && w==128.f);
    xyz[0]=-3000;
    CHECK(!dotr_b_mesh_point(xyz,camera,center,NULL) && center[0]==0x80008000);
    CHECK(dotr_b_sheet(5,7)==8 && !dotr_b_sheet(5,8) && dotr_b_sheet(4,15)==24);
    for(unsigned i=0;i<10;i++) {
        int rect[6]={4,0x30f};
        static const unsigned columns[]={4,2,4,8,2,2,1,1,1,1};
        unsigned w=widths[i]/columns[i],h=heights[i]/(counts[i]/columns[i]);
        for(unsigned frame=0;frame<counts[i];++frame) {
            dotr_b_mesh_frame(rect,frame,i);
            CHECK(rect[2]==(int)(w*(frame%columns[i])) && rect[3]==rect[2]+(int)w);
            CHECK(rect[4]==(int)(h*(frame/columns[i])) && rect[5]==rect[4]+(int)h);
        }
        CHECK(rect[3]==(int)widths[i] && rect[5]==(int)heights[i]);
        for(unsigned lit=0;lit<2;lit++) {
            _Alignas(8) unsigned char p[116]={0};
            dotr_mesh_begin(p,lit ? DOTR_MESH_LIT : DOTR_MESH_SHEET);
            dotr_b_mesh_tile(p,rect,24);
            dotr_mesh_t *m=(void *)p;
            CHECK(m->surface==24 && m->blend==DOTR_MESH_DARK && m->texels && m->crop);
            CHECK(mesh_word(p+24+3*(lit ? 24 : 16))==(widths[i]<<4 | heights[i]<<20));
            CHECK(!mesh_word(p+112));
        }
        dotr_b_mesh_frame(rect,counts[i],i);
        CHECK(!rect[2] && !rect[3] && !rect[4] && !rect[5]);
    }
}
static unsigned transfer_steps(void) {
    unsigned n=0;
    for(unsigned i=0;i<sizeof scene.view/sizeof *scene.view;i++) {
        const pvr_txr_surface_t *s=scene.view+i;
        if(s->vram) n+=2*((s->byte_size+32767)/32768);
    }
    return n;
}
static void flare_order(void) {
    _Alignas(32) orbit_quad_t q[3]={0};
    _Alignas(32) unsigned char bytes[320];
    dotr_field_packet_buffer_t dst={bytes,319,0};
    pool.arc=true;
    pool.out=&dst;
    pool.packets=(void *)q;
    pool.count=3;
    q[0].v[1].oargb=q[2].v[1].oargb=12;
    q[0].v[0].argb=7;
    q[2].v[0].argb=9;
    q[1].v[0].oargb=3;
    CHECK(dotr_battle_pool_flare_tail(&dst)==-ENOSPC && pool.count==3 && !dst.bytes);
    dst.capacity=sizeof bytes;
    CHECK(!dotr_battle_pool_flare_tail(&dst) && dst.bytes==320);
    CHECK(pool.count==1 && q[0].v[0].oargb==3);
    CHECK(((pvr_vertex_t *)(bytes+32))->argb==9 && ((pvr_vertex_t *)(bytes+192))->argb==7);
    pool.arc=false;
    pool.out=NULL;
    pool.packets=NULL;
    pool.count=0;
}
int main(void) {
    flare_order();
    sprite_frames();
    float xyz[4]={0},depth=-1;
    dotr_b_mesh_depth(xyz,&depth);
    CHECK(depth==128);
    xyz[0]=4096;
    depth=33;
    dotr_b_mesh_depth(xyz,&depth);
    CHECK(depth==33);
    const unsigned ids[]={17,21,24,35,56,59,61,62,63,505,507,508,512,516,525,529,534,536,537,541,542,543,544,546,548,555,560,600,602,610,620,621,625};
    for(unsigned i=0;i<sizeof ids/sizeof *ids;++i) run(ids[i]);
    tiny_strips();
    packet_order();
    feedback();
    scatter();
    CHECK(reads && reads==transfer_steps());
    CHECK(!close_c_scene() && releases==allocs);
    CHECK(prepare_c_scene(1,dotr_c_scene_mask(62))==-EAGAIN);
    CHECK(!close_c_scene() && releases==allocs);
    memset(&cards,0,sizeof cards);
    reads=0;
    for(unsigned i=0;i<sizeof b_recipes/sizeof *b_recipes;++i) run_b_mesh(b_recipes+i);
    CHECK(reads && reads==transfer_steps());
    CHECK(!close_c_scene() && releases==allocs);
    return c_scene_result();
}
