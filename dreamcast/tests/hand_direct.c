/* Real hand capture polling, reader, compositors and SDK residency.
 * The disc, VRAM aperture and draw submission are controlled. */
#include "duel_hand_media.h"
#include "dreamcast/file_disc.h"
#include "sha256.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { SLOT = DOTR_SMALL_CARD_WORDS * 2, SLOTS = 5 };
extern const uint8_t bases[], backs[], skins[];
static const uintptr_t aperture = PVR_RAM_INT_BASE + 0x10000u;
static _Alignas(32) uint8_t video[SLOTS * SLOT], scratch[SLOT], packets[32];
static _Alignas(32) uint16_t reference[DOTR_SMALL_CARD_WORDS];
static dotr_duel_hand_media_t owner;
static dotr_duel_hand_frame_t bank;
static dotr_gallery_cache_t gallery;
static dotr_gallery_queue_t queue = {.cache=&gallery};
static unsigned reads, staged, uploads, drawn, corrupt, wait, released;
static unsigned ticket_id, binds;
volatile unsigned checks, failures, first;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures++) first = __LINE__; } } while(0)

int *__errno(void) { static int e; return &e; }
int hardware_sys_mode(int *region) { CHECK(!region); return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t n) { CHECK(n == sizeof(video)); return (pvr_ptr_t)aperture; }
void pvr_mem_free(pvr_ptr_t p) {
    CHECK((uintptr_t)p == aperture && !owner.direct.request);
    ++released;
}
void *aligned_alloc(size_t a, size_t n) { CHECK(a == 32 && n == SLOT); return scratch; }
void free(void *p) { CHECK(!p || p == scratch); }
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    CHECK(!s->owns_vram);
    memset(s, 0, sizeof(*s));
}
int pvr_txr_surface_upload(const pvr_txr_surface_t *s, const void *src, size_t n, pvr_txr_transfer_t t) {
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
    CHECK(n == SLOT/2 && at % n == 0 && at + n <= bytes && cap == SLOT - at % SLOT);
    CHECK((uintptr_t)dest == aperture + i*SLOT + at%SLOT);
    *r = (dotr_vram_read_t){.request=(void *)(bases + at), .bytes=n,
                            .destination=video + ((uintptr_t)dest - aperture)};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request && owner.cache.slots[owner.reservation.slot].pin_count == 1);
    if(wait) return -EAGAIN;
    memcpy(r->destination, r->request, r->bytes);
    if(corrupt) ((uint8_t *)r->destination)[r->bytes - 1] ^= 1;
    int rc = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return rc;
}
int dotr_file_read_exact_sectors(const char *path, unsigned total, unsigned off, void *dst, unsigned n,
                                 dotr_file_exact_complete_t cb, void *context, uint32_t *ticket) {
    CHECK(!strcmp(path, "UI/DUELBACK.PVR") && total == 67584 && off+n <= total);
    memcpy(dst, backs+off, n);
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
int dotr_duel_card_bind(dotr_duel_card_binding_t *out, const pvr_txr_surface_t *s,
                        bool large, pvr_list_t list, bool depth) {
    ++binds;
    (void)out;
    CHECK(!large && s->byte_size == SLOT && list == PVR_LIST_TR_POLY && depth);
    return 0;
}
int dotr_duel_card_bind_field(dotr_duel_card_binding_t *b, const pvr_txr_surface_t *s,
                              pvr_list_t list, bool depth) {
    return dotr_duel_card_bind(b, s, true, list, depth);
}
int dotr_duel_card_bind_effect(dotr_duel_card_binding_t *b, const pvr_txr_surface_t *s,
                               bool large, enum dotr_duel_card_draw_mode mode) {
    (void)b; (void)s; (void)large; (void)mode;
    CHECK(0);
    return -EINVAL;
}
int dotr_duel_card_append(const dotr_duel_card_draw_t *card, const dotr_duel_card_binding_t *b,
                          void *dst, size_t size, size_t *written) {
    (void)card; (void)b; (void)written;
    CHECK(dst == packets && size == sizeof(packets) && !owner.direct.request && !owner.reserved);
    ++drawn;
    return 0;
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
        CHECK(poll(NULL)==-EAGAIN && !bank.count && owner.band==1);
        CHECK(!poll(NULL) && bank.count==1);
        unsigned slot = bank.cards[0].handle.slot;
        CHECK(!memcmp(video + slot*SLOT, reference, SLOT));
        CHECK(!dotr_duel_hand_media_release(&owner,&bank));
        begin(face, skin, 2, 0);
        CHECK(!poll(NULL) && bank.cards[0].handle.slot==slot && reads==2*(i+1));
        CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    }
    CHECK(!uploads && !staged && !owner.field.scratch && drawn==10);
    dotr_duel_hand_draw_t hand = {.count=6};
    uint16_t warm_rows[DOTR_HAND_CARD_COUNT] = {0};
    for(unsigned i=0;i<6;++i)
        hand.cards[i].material=(dotr_duel_card_material_t){.face=DOTR_CARD_BACK,.skin=i<3 ? 8 : 9};
    unsigned before=binds;
    CHECK(!dotr_duel_hand_media_begin(&owner,&hand,warm_rows,2,packets,sizeof(packets),0));
    CHECK(!poll(NULL) && bank.count==6 && drawn==16 && binds==before+2 && reads==10);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    begin(DOTR_CARD_BACK,9,3,0);
    CHECK(poll(NULL)==-EAGAIN && poll(NULL)==-EAGAIN);
    corrupt=1;
    CHECK(poll(NULL)==-EBADMSG && !bank.count && drawn==16);
    CHECK(!dotr_duel_hand_media_discard(&owner) && !owner.reserved);
    corrupt=0;
    begin(DOTR_CARD_BACK,9,3,0);
    CHECK(poll(NULL)==-EAGAIN && poll(NULL)==-EAGAIN && !poll(NULL));
    CHECK(!dotr_duel_hand_media_release(&owner,&bank) && reads==14);
    begin(DOTR_CARD_BACK,9,3,128);
    int rc=-EAGAIN;
    for(unsigned n=0; n<8 && rc==-EAGAIN; ++n) rc=poll(NULL);
    CHECK(!rc && staged==2 && uploads==1 && reads==14);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    /* A warm tinted back stays pinned during cancellation of a second
     * cold card. It must be released only after the writer retires. */
    dotr_duel_hand_draw_t pair = {.count=2};
    uint16_t rows[DOTR_HAND_CARD_COUNT] = {0};
    pair.cards[0].material = owner.capture.cards[0].material;
    pair.cards[1].material = (dotr_duel_card_material_t){.face=DOTR_CARD_BLANK,.skin=7};
    CHECK(!dotr_duel_hand_media_begin(&owner,&pair,rows,3,packets,sizeof(packets),0));
    CHECK(poll(NULL)==-EAGAIN && owner.pending.count==1 && !bank.count);
    CHECK(poll(NULL)==-EAGAIN && owner.band==1);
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
    CHECK(!poll(other) && uploads==2 && reads==16 && staged==2);
    CHECK(*(uint16_t *)video==0x8123);
    CHECK(dotr_duel_hand_media_close(&owner)==-EAGAIN && released==1);
    CHECK(!dotr_duel_hand_media_release(&owner,&bank));
    CHECK(!dotr_duel_hand_media_close(&owner) && released==2);
    hand_result();
    return !!failures;
}
