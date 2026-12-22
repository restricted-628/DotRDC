/* Exercise the actual on-demand owners with cooked assets and a delayed
 * in-memory disc. Split the catalogs to fit the SH simulator aperture. */
#include "ready_texture_read.h"
#define BLOB(name,path) extern const unsigned char name[]; \
    __asm__(".section .rodata\n.balign 32\n_" #name ":\n.incbin \"" path "\"\n.text")
#ifdef TEST_MESH
#include "../graphics/battle_pool.c"
#ifdef TEST_B
BLOB(images,"UI/BATMESH.PVR");
#else
BLOB(images,"UI/CEFFECT.PVR");
#endif
#else
#include "../graphics/campaign_map_route.c"
BLOB(images,"UI/MAPFACE.PVR");
BLOB(panels,"UI/CAMDEPT.PVR");
#include "campaign_narration.h"
#endif

static _Alignas(32) unsigned char scratch[524288];
static unsigned allocated;
static const unsigned char *data;
static const char *file;
static size_t expected_size, next_offset;
static bool wait_once, corrupt;
volatile unsigned checks, failures, first, requests, verified, bytes;
#define CHECK(expr) do { ++checks; if(!(expr) && !failures++) first=__LINE__; } while(0)
int *__errno(void) { static int e; return &e; }

int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h,
                          pvr_txr_surface_format_t fmt, pvr_txr_surface_layout_t layout, bool mip) {
    size_t n=layout==PVR_TXR_SURFACE_VQ ? w*h/4+2048 : w*h*2;
    CHECK(!mip && n<=sizeof scratch-allocated);
    if(n>sizeof scratch-allocated) return -1;
    *s=(pvr_txr_surface_t){.vram=(pvr_ptr_t)(scratch+allocated),.capacity=n,.byte_size=n,
                           .format=fmt,.layout=layout,.width=w,.height=h};
    allocated+=n;
    return 0;
}

int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t size,
                                size_t offset, void *dst, size_t n, size_t cap) {
    CHECK(!r->request && !strcmp(path,file) && size==expected_size);
    CHECK(offset==next_offset && offset+n<=size && n==cap && !(n%2048));
    if(n>cap || offset+n>size) return -ERANGE;
    ++requests;
    bytes+=n;
    wait_once=true;
    *r=(dotr_vram_read_t){.destination=dst,.request=(void *)(data+offset),.bytes=n};
    return 0;
}
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request);
    if(wait_once) { wait_once=false; return -EAGAIN; }
    memcpy(r->destination,r->request,r->bytes);
    if(corrupt) ((unsigned char *)r->destination)[r->bytes-1]^=1;
    *r=(dotr_vram_read_t){0};
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { (void)r; CHECK(false); }

#ifdef TEST_MESH
static void exercise(void) {
    data=images;
#ifdef TEST_B
    const unsigned base=24, count=sizeof b_views/sizeof *b_views;
    file="/cd/UI/BATMESH.PVR";
    expected_size=B_MESH_BYTES;
#else
    const unsigned base=0, count=sizeof c_views/sizeof *c_views;
    file="/cd/UI/CEFFECT.PVR";
    expected_size=C_SCENE_BYTES;
#endif
    for(unsigned id=1;id<count;++id) {
        const unsigned k=base+id;
        const c_view_t *v=mesh_view(k);
        next_offset=(base ? b_ranges : c_ranges)[v->first].offset;
        allocated=0;
        int rc=-EAGAIN;
        unsigned calls=0;
        while(rc==-EAGAIN && calls<20) {
            ++calls;
            rc=prepare_view(k);
        }
        CHECK(!rc && !scene.progress && !scene.read.request);
        CHECK(calls==2+(allocated+32767)/32768);
        CHECK(!prepare_view(k) && requests==id);
        verified+=calls-2;
    }
    CHECK(bytes==expected_size);
}
#else
static unsigned bound;
int dotr_campaign_face_bind(dotr_campaign_face_binding_t *out,unsigned id,const pvr_txr_surface_t *s) {
    CHECK(out==route->bindings+id && s==&route->face[id].surface && route->face[id].bands==4);
    ++bound;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) { (void)s; return 0; }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *dst,pvr_list_t l,int fmt,int w,int h,pvr_ptr_t tex,pvr_filter_mode_t filter) {
    (void)l; (void)fmt; (void)filter;
    CHECK(w && h==256 && tex);
    memset(dst,0,sizeof *dst);
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) { (void)h; (void)c; }
static void exercise(void) {
    static route_t map;
    route=&map;
    data=images;
    file="/cd/UI/MAPFACE.PVR";
    expected_size=FACES*131072;
    for(unsigned n=0;n<FACES;++n) {
        unsigned id=FACES-1-n;
        allocated=0;
        next_offset=id*131072;
        for(int i=0;i<5;++i) CHECK(poll_face(id)==-EAGAIN && bound==n);
        CHECK(!poll_face(id) && bound==n+1 && !poll_face(id) && requests==n+1);
        verified+=4;
    }
    allocated=0;
    static dotr_campaign_narration_t a;
    data=panels;
    file="/cd/UI/CAMDEPT.PVR";
    expected_size=393216;
    for(unsigned i=0;i<2;++i) {
        next_offset=i*131072;
        unsigned parts=i ? 8 : 4;
        for(unsigned j=0;j<parts+1;++j)
            CHECK(dotr_campaign_departure_panels_poll(&a,1,i)==-EAGAIN);
        CHECK(!dotr_campaign_departure_panels_poll(&a,1,i));
        CHECK(requests==FACES+1+i && allocated==next_offset+parts*32768);
        verified+=parts;
    }
    /* Last-band corruption must not publish a portrait. */
    allocated=next_offset=0;
    map.face[0]=(image_t){0};
    corrupt=true;
    data=images;
    file="/cd/UI/MAPFACE.PVR";
    expected_size=FACES*131072;
    for(int i=0;i<5;++i) CHECK(poll_face(0)==-EAGAIN);
    CHECK(poll_face(0)==-EBADMSG && bound==FACES);
}
#endif
__attribute__((noinline)) void span_result(void) { __asm__ volatile("nop"); }
int main(void) {
    exercise();
    span_result();
    return failures!=0;
}
