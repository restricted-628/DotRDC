/* Real hand capture polling, reader, compositors and SDK residency.
 * The disc, VRAM aperture and draw submission are controlled. */
#include "duel_hand_media.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#undef DOTR_SHARED_PACKET_HELPERS
#define dotr_ready_texture_verify verify_mapped
#include "ready_texture_read.h"
#undef dotr_ready_texture_verify
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { SLOT = DOTR_SMALL_CARD_WORDS * 2, SLOTS = 5 };
extern const uint8_t bases[], backs[], skins[];
extern const uint8_t field[], details[];
enum { FIELD_BYTES = DOTR_FIELD_CARD_WORDS * 2 };
static _Alignas(32) uint8_t wide[FIELD_BYTES], decorations[13792];
static pvr_txr_residency_slot_t field_slot;
static pvr_txr_surface_t field_surface;
static dotr_duel_small_card_key_t field_key;
static unsigned wide_uploads, wide_releases, wide_binds;
static const uintptr_t aperture = PVR_RAM_INT_BASE + 0x10000u;
static _Alignas(32) uint8_t video[SLOTS * SLOT], scratch[SLOT], packets[DOTR_HAND_CARD_COUNT*160];
static _Alignas(32) uint16_t reference[DOTR_SMALL_CARD_WORDS];
static dotr_duel_hand_media_t owner;
static dotr_duel_hand_frame_t bank;
static dotr_gallery_cache_t gallery;
static dotr_gallery_queue_t queue = {.cache=&gallery};
static unsigned reads, staged, uploads, drawn, corrupt, wait, released;
static unsigned ticket_id, binds;
/* Keep the exact device address in the request, translate only for
 * controlled transfers and the verifier's CPU view of the aperture. */
int dotr_ready_texture_verify(const volatile uint32_t *src, size_t n, const dotr_model_extent_t *extent) {
    return verify_mapped((const volatile uint32_t *)(video + ((uintptr_t)src - aperture)), n, extent);
}
volatile unsigned checks, failures, first;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures++) first = __LINE__; } } while(0)

int *__errno(void) { static int e; return &e; }
int hardware_sys_mode(int *region) { CHECK(!region); return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t n) {
    if(n == FIELD_BYTES) return (pvr_ptr_t)(aperture + sizeof(video));
    CHECK(n == sizeof(video)); return (pvr_ptr_t)aperture;
}
void pvr_mem_free(pvr_ptr_t p) {
    if((uintptr_t)p == aperture + sizeof(video)) { ++wide_releases; return; }
    CHECK((uintptr_t)p == aperture && !owner.direct.request);
    ++released;
}
void *calloc(size_t n, size_t size) {
    CHECK(n == 1);
    if(size == sizeof field_slot) return &field_slot;
    if(size == sizeof field_surface) return &field_surface;
    CHECK(size == sizeof field_key);
    return &field_key;
}
void *aligned_alloc(size_t a, size_t n) {
    CHECK(a == 32);
    if(n == sizeof decorations) return decorations;
    CHECK(n == SLOT || n == 18528);
    return scratch;
}
void free(void *p) {
    CHECK(!p || p == scratch || p == decorations || p == &field_slot ||
          p == &field_surface || p == &field_key);
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(!s->owns_vram);
    memset(s, 0, sizeof(*s));
}
int pvr_txr_surface_upload(const pvr_txr_surface_t *s, const void *src, size_t n, pvr_txr_transfer_t t) {
    if(n == FIELD_BYTES) {
        CHECK(t == PVR_TXR_TRANSFER_DMA && (uintptr_t)s->vram == aperture + sizeof(video));
        memcpy(wide, src, n);
        ++wide_uploads;
        return 0;
    }
    CHECK(t == PVR_TXR_TRANSFER_DMA && n == SLOT && src == scratch);
    memcpy(video + ((uintptr_t)s->vram - aperture), src, n);
    ++uploads;
    return 0;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t bytes, size_t at,
                               void *dest, size_t n, size_t cap) {
    unsigned i = owner.reservation.slot;
    CHECK(!strcmp(path, "/cd/UI/HANDBASE.PVR") && bytes == sizeof(video));
    CHECK(!r->request && i < SLOTS && owner.cache.slots[i].state == PVR_TXR_RESIDENCY_LOADING);
    CHECK(n == SLOT && at % n == 0 && at + n <= bytes && cap == SLOT);
    CHECK((uintptr_t)dest == aperture + i*SLOT + at%SLOT);
    *r = (dotr_vram_read_t){.request=(void *)(bases + at), .bytes=n,
                            .destination=dest};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request && owner.cache.slots[owner.reservation.slot].pin_count == 1);
    if(wait) return -EAGAIN;
    uint8_t *dst = video + ((uintptr_t)r->destination - aperture);
    memcpy(dst, r->request, r->bytes);
    if(corrupt) dst[r->bytes - 1] ^= 1;
    int rc = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return rc;
}
int dotr_file_read_exact_sectors(const char *path, unsigned total, unsigned off, void *dst, unsigned n,
                                 dotr_file_exact_complete_t cb, void *context, uint32_t *ticket) {
    const int skin = !strcmp(path, "UI/CARDSKIN.PVR");
    const uint8_t *src;
    if(!strcmp(path,"UI/DUELFLD.PVR")) src=field;
    else if(!strcmp(path,"UI/DUELLARG.PVR")) src=details;
    else {
        CHECK(skin ? total == 264192 : (!strcmp(path, "UI/DUELBACK.PVR") && total == 67584));
        src=skin ? skins : backs;
    }
    CHECK(off+n <= total);
    memcpy(dst, src+off, n);
    *ticket = ++ticket_id;
    ++staged;
    cb(context, *ticket, n);
    return 0;
}
int dotr_file_cancel_exact(uint32_t id) { (void)id; CHECK(0); return -EINVAL; }
static int verify(const void *data, size_t bytes, const uint8_t hash[32]) {
    ovl_sha256_t sha;
    uint8_t actual[32];
    ovl_sha256_init(&sha);
    ovl_sha256_update(&sha, data, bytes);
    ovl_sha256_final(&sha, actual);
    return !memcmp(actual, hash, 32);
}
/* Intercept hardware header compilation. The real binder, depth
 * selection, UV scaling and strip writer run for the moving hand. */
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->format==PVR_TXR_SURFACE_ARGB1555 || s->format==PVR_TXR_SURFACE_ARGB4444);
    return s->format==PVR_TXR_SURFACE_ARGB1555 ? PVR_TXRFMT_ARGB1555 : PVR_TXRFMT_ARGB4444;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c, pvr_list_t list, int fmt, int width, int height,
                      pvr_ptr_t vram, pvr_filter_mode_t filter) {
    (void)fmt;
    CHECK(list==PVR_LIST_TR_POLY && filter==PVR_FILTER_BILINEAR && height==width*2);
    if(width==DOTR_FIELD_CARD_WIDTH) {
        CHECK((uintptr_t)vram==aperture+sizeof(video));
        ++wide_binds;
    } else CHECK(width==128 && (uintptr_t)vram>=aperture && (uintptr_t)vram<aperture+sizeof(video));
    ++binds;
    memset(c,0,sizeof(*c));
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(!owner.direct.request && !owner.reserved);
    memset(h,0,sizeof(*h));
    h->cmd=c->depth.comparison;
}
int __real_dotr_duel_card_append(const dotr_duel_card_draw_t *,const dotr_duel_card_binding_t *,
                                 void *,size_t,size_t *);
int __wrap_dotr_duel_card_append(const dotr_duel_card_draw_t *card,const dotr_duel_card_binding_t *b,
                                 void *dst,size_t size,size_t *written) {
    CHECK(dst==packets && size==sizeof(packets) && !owner.direct.request && !owner.reserved);
    ++drawn;
    return __real_dotr_duel_card_append(card,b,dst,size,written);
}

static void begin(unsigned face, unsigned skin, unsigned generation, unsigned alpha) {
    uint16_t rows[DOTR_HAND_CARD_COUNT] = {0};
    dotr_duel_hand_draw_t draw = {.count=1};
    draw.cards[0].material = (dotr_duel_card_material_t){
        .face=face, .skin=skin, .tint_mode=1, .tint={30,50,90,alpha},
    };
    CHECK(!dotr_duel_hand_media_begin(&owner,&draw,rows,generation,packets,sizeof(packets),0));
}
static int poll(const dotr_duel_card_skin_view_t *views) {
    size_t written = 0;
    return dotr_duel_hand_media_poll(&owner, 1, views, &bank, &written);
}

static unsigned snapshots;
static int collect(dotr_duel_hand_draw_t *draw) {
    ++snapshots;
    draw->count = 5;
    for(unsigned i = 0; i < 5; ++i)
        draw->cards[i].material = (dotr_duel_card_material_t){
            .face=DOTR_CARD_FACE, .skin=1, .picture=i, .alternate_picture=UINT16_MAX
        };
    return 0;
}
/* Change size at every hand position. Hold the outgoing five small
 * loans until the replacement is ready, then retire both banks. */
static void summon(dotr_duel_hand_draw_t deal, const uint16_t *rows, unsigned selected) {
    deal.cards[selected].material.large=true;
    deal.cards[selected].material.name=320;
    deal.cards[selected].material.show_stats=true;
    deal.cards[selected].material.level=1;
    deal.cards[selected].mode=DOTR_CARD_HAND_FOREGROUND;
    for(unsigned i=0;i<5;++i) {
        deal.cards[i].count=4;
        for(unsigned j=0;j<4;++j) {
            deal.cards[i].corners[j].reciprocal_w=1;
            deal.cards[i].corners[j].u=(j==1 || j==2) ? (i==selected ? 256 : 120) : 0;
            deal.cards[i].corners[j].v=j>=2 ? (i==selected ? 368 : 180) : 0;
        }
    }
    dotr_duel_hand_frame_t mixed={0};
    CHECK(!dotr_duel_hand_media_begin(&owner,&deal,rows,2,packets,sizeof(packets),0));
    size_t written=0;
    int rc=-EAGAIN;
    for(unsigned n=0;n<32 && rc==-EAGAIN;n++) {
        rc=dotr_duel_hand_media_poll(&owner,1,NULL,&mixed,&written);
        if(rc==-EAGAIN) CHECK(!mixed.count && owner.pending.count==selected);
    }
    CHECK(!rc && mixed.count==5 && wide_uploads==selected+1 && wide_binds==selected+1);
    CHECK(written==800);
    for(unsigned i=0;i<5;++i) {
        const pvr_poly_hdr_t *h=(const void *)(packets+160*i);
        const pvr_vertex_t *v=(const void *)(h+1);
        CHECK(h->cmd==(i==selected ? PVR_DEPTHCMP_ALWAYS : PVR_DEPTHCMP_GEQUAL));
        CHECK(v[3].flags==PVR_CMD_VERTEX_EOL && v[3].u==(i==selected ? 1.0f : 120.0f/128));
        CHECK(v[3].v==(i==selected ? 368.0f/512 : 180.0f/256));
    }
    CHECK(field_slot.pin_count==1 && !gallery.slots[0].refs);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank) && field_slot.pin_count==1);
    CHECK(!dotr_duel_hand_media_release(&owner,&mixed) && !field_slot.pin_count);
}

__attribute__((noinline,used)) void hand_result(void) { __asm__ volatile(""); }
int main(void) {
    static const uint32_t crc[DOTR_GALLERY_ROWS];
    gallery.native_crc32 = crc;
    CHECK(!dotr_duel_hand_media_open(&owner, SLOTS, 1, &queue, verify));
    CHECK(!dotr_duel_hand_media_enable_campaign_backs(&owner));
    for(unsigned i=0; i<SLOTS; ++i) {
        unsigned face = !i ? DOTR_CARD_BLANK : i<3 ? DOTR_CARD_CONCEALED : DOTR_CARD_BACK;
        unsigned skin = !i ? 7 : 8 + ((i-1)%2);
        const uint8_t *source = i<3 ? skins : backs;
        const uint8_t *indices = source + 2048 + (i<3 ? i+5 : i-3)*DOTR_CARD_SKIN_BYTES;
        uint16_t palette[256];
        for(unsigned p=0; p<256; ++p) {
            const uint8_t *color = source + p*4;
            palette[p] = (color[3]>>7)<<15 | (color[2]>>3)<<10 | (color[1]>>3)<<5 | (color[0]>>3);
        }
        memcpy(reference, indices, DOTR_CARD_SKIN_BYTES);
        dotr_duel_card_skin_view_t view = {(const uint8_t *)reference, palette, face, skin};
        dotr_duel_card_material_t material = {.face=face, .skin=skin};
        CHECK(!dotr_duel_small_card_canvas(reference, DOTR_SMALL_CARD_WORDS, &material, &view, NULL));
        CHECK(!memcmp(reference, bases + i*SLOT, SLOT));
        begin(face, skin, 2, 0);
        CHECK(poll(NULL)==-EAGAIN && !bank.count && owner.band==0);
        CHECK(poll(NULL)==-EAGAIN && !bank.count && owner.band==1 && !owner.direct.request);
        CHECK(!poll(NULL) && bank.count==1);
        unsigned slot = bank.cards[0].handle.slot;
        CHECK(!memcmp(video + slot*SLOT, reference, SLOT));
        CHECK(!dotr_duel_hand_media_release(&owner,&bank));
        begin(face, skin, 2, 0);
        CHECK(!poll(NULL) && bank.cards[0].handle.slot==slot && reads==i+1);
        CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    }
    CHECK(!uploads && !staged && !owner.field.scratch && drawn==10);
    dotr_duel_hand_draw_t hand = {.count=6};
    uint16_t warm_rows[DOTR_HAND_CARD_COUNT] = {0};
    for(unsigned i=0;i<6;++i)
        hand.cards[i].material=(dotr_duel_card_material_t){.face=DOTR_CARD_BACK,.skin=i<3 ? 8 : 9};
    unsigned before=binds;
    CHECK(!dotr_duel_hand_media_begin(&owner,&hand,warm_rows,2,packets,sizeof(packets),0));
    CHECK(!poll(NULL) && bank.count==6 && drawn==16 && binds==before+2 && reads==5);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    begin(DOTR_CARD_BACK,9,3,0);
    corrupt=1;
    CHECK(poll(NULL)==-EAGAIN && poll(NULL)==-EAGAIN);
    CHECK(poll(NULL)==-EBADMSG && !bank.count && drawn==16);
    CHECK(!dotr_duel_hand_media_discard(&owner) && !owner.reserved);
    corrupt=0;
    begin(DOTR_CARD_BACK,9,3,0);
    CHECK(poll(NULL)==-EAGAIN && poll(NULL)==-EAGAIN && !poll(NULL));
    CHECK(!dotr_duel_hand_media_release(&owner,&bank) && reads==7);
    begin(DOTR_CARD_BACK,9,3,128);
    int rc=-EAGAIN;
    for(unsigned n=0; n<8 && rc==-EAGAIN; ++n) rc=poll(NULL);
    CHECK(!rc && staged==2 && uploads==1 && reads==7);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    /* A warm tinted back stays pinned during cancellation of a second
     * cold card. It must be released only after the writer retires. */
    dotr_duel_hand_draw_t pair = {.count=2};
    uint16_t rows[DOTR_HAND_CARD_COUNT] = {0};
    pair.cards[0].material = owner.capture.cards[0].material;
    pair.cards[1].material = (dotr_duel_card_material_t){.face=DOTR_CARD_BLANK,.skin=7};
    CHECK(!dotr_duel_hand_media_begin(&owner,&pair,rows,3,packets,sizeof(packets),0));
    CHECK(poll(NULL)==-EAGAIN && owner.pending.count==1 && !bank.count);
    CHECK(owner.direct.request && owner.band==0);
    const unsigned pinned = owner.pending.cards[0].handle.slot;
    CHECK(pinned != owner.reservation.slot && owner.cache.slots[pinned].pin_count==1);
    wait=1;
    CHECK(dotr_duel_hand_media_close(&owner)==-EAGAIN && owner.direct.cancelled && !released);
    CHECK(owner.pending.count==1 && owner.cache.slots[pinned].pin_count==1);
    wait=0;
    CHECK(!dotr_duel_hand_media_close(&owner) && released==1);
    CHECK(!dotr_duel_hand_media_open(&owner,SLOTS,1,&queue,verify));
    static const uint16_t borrowed[256] = {0x8123};
    static const uint8_t pixels[DOTR_CARD_SKIN_BYTES];
    dotr_duel_card_skin_view_t other[2] = {{pixels,borrowed,DOTR_CARD_BACK,8}};
    begin(DOTR_CARD_BACK,8,2,0);
    CHECK(!poll(other) && uploads==2 && reads==8 && staged==2);
    CHECK(*(uint16_t *)video==0x8123);
    CHECK(dotr_duel_hand_media_close(&owner)==-EAGAIN && released==1);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    CHECK(!dotr_duel_hand_media_close(&owner) && released==2);
    gallery.initialized = true;
    gallery.slots[0] = (dotr_gallery_slot_t){.count=8,.verified=255};
    CHECK(!dotr_duel_hand_media_open(&owner,SLOTS,1,&queue,verify));
    const unsigned draws_before = drawn;
    rc = -EAGAIN;
    for(unsigned n=0; n<32 && rc==-EAGAIN; ++n)
        rc=dotr_duel_hand_media_warm(&owner,collect);
    CHECK(!rc && snapshots==1 && uploads==7 && drawn==draws_before);
    CHECK(!owner.active && !owner.pending.count && !gallery.slots[0].refs);
    CHECK(!dotr_duel_hand_media_warm(&owner,collect) && snapshots==1);
    for(unsigned i=0; i<5; ++i) CHECK(!owner.cache.slots[i].pin_count);
    const unsigned warm_reads = staged;
    dotr_duel_hand_draw_t deal = {0};
    collect(&deal);
    for(unsigned i=0; i<5; ++i) rows[i]=i;
    CHECK(!dotr_duel_hand_media_enable_field(&owner,1));
    for(unsigned i=0;i<5;++i) {
        const unsigned prior=drawn;
        CHECK(!dotr_duel_hand_media_begin(&owner,&deal,rows,2,packets,sizeof(packets),0));
        CHECK(!poll(NULL) && bank.count==5 && uploads==7 && drawn==prior+5);
        if(!i) CHECK(staged==warm_reads);
        summon(deal,rows,i);
    }
    CHECK(!dotr_duel_hand_media_close(&owner) && released==3 && wide_releases==1);
    hand_result();
    return !!failures;
}
