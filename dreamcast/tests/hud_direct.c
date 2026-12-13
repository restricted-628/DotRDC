/* Start at the last banner reads. Exercise real HUD selection, SHA and
 * frame leases with a controlled file service and VRAM aperture. */
#include "duel_window_assets.c"
#include "duel_window_media.c"
#include "dreamcast/file_disc.h"

extern const uint8_t pad[], pages[];
static _Alignas(32) uint8_t controller[2048], atlas[32768];
static dotr_duel_window_media_t hud;
static unsigned pending, corrupt, releases;
volatile unsigned checks, failures, first;
#define CHECK(v) do { ++checks; if(!(v)) { if(!failures++) first = __LINE__; } } while(0)

int *__errno(void) { static int e; return &e; }
static _Alignas(32) uint8_t staging[2048], face_tex[8192];
extern const uint8_t faces[];
void *aligned_alloc(size_t alignment, size_t bytes) {
    CHECK(alignment == 32 && bytes == sizeof(staging));
    return staging;
}
void free(void *p) { CHECK(!p || p == staging); }
pvr_ptr_t pvr_mem_malloc(size_t n) { (void)n; CHECK(0); return NULL; }
void pvr_mem_free(pvr_ptr_t p) { (void)p; CHECK(0); }
int pvr_txr_surface_bind(pvr_txr_surface_t *s, pvr_ptr_t p, size_t n, uint32_t w, uint32_t h,
                         pvr_txr_surface_format_t f, pvr_txr_surface_layout_t l, bool mip) {
    (void)s; (void)p; (void)n; (void)w; (void)h; (void)f; (void)l; (void)mip;
    CHECK(0); return -EINVAL;
}
int pvr_txr_surface_alloc(pvr_txr_surface_t *s, uint32_t w, uint32_t h, pvr_txr_surface_format_t f,
                          pvr_txr_surface_layout_t layout, bool mip) {
    const bool map = s == &hud.controller;
    if(s == &hud.portraits) {
        CHECK(!s->vram && w == 128 && h == 32 && f == PVR_TXR_SURFACE_ARGB1555);
        CHECK(layout == PVR_TXR_SURFACE_TWIDDLED && !mip);
        s->vram = (pvr_ptr_t)face_tex;
        s->byte_size = s->capacity = sizeof(face_tex);
        return 0;
    }
    CHECK(!s->vram && (map || s == &hud.lesson));
    CHECK(layout == PVR_TXR_SURFACE_TWIDDLED && !mip && w == h && w == (map ? 32 : 256));
    CHECK(f == (map ? PVR_TXR_SURFACE_ARGB1555 : PVR_TXR_SURFACE_PAL4BPP));
    s->vram = (pvr_ptr_t)(map ? controller : atlas);
    s->byte_size = s->capacity = map ? sizeof(controller) : sizeof(atlas);
    return 0;
}
void pvr_txr_surface_release(pvr_txr_surface_t *s) {
    if(s->vram) {
        CHECK(!hud.direct.request && !hud.assets.frames[0]);
        ++releases;
        memset(s, 0, sizeof(*s));
    }
}
/* Neither HUD texture may take a staged read or a CPU-to-VRAM upload. */
int dotr_file_read_exact_sectors(const char *path, unsigned total, unsigned off, void *dst, unsigned n,
                                 dotr_file_exact_complete_t cb, void *ctx, uint32_t *ticket) {
    (void)path; (void)total; (void)off; (void)dst; (void)n; (void)cb; (void)ctx; (void)ticket;
    CHECK(0); return -EINVAL;
}
int dotr_file_cancel_exact(uint32_t id) { (void)id; CHECK(0); return -EINVAL; }
int pvr_txr_surface_upload_part(const pvr_txr_surface_t *s, size_t off, const void *src,
                                size_t n, pvr_txr_transfer_t t) {
    (void)s; (void)off; (void)src; (void)n; (void)t;
    CHECK(0); return -EINVAL;
}
static int staged_verify(const void *data, size_t n, const uint8_t hash[32]) {
    (void)data; (void)n; (void)hash; CHECK(0); return 0;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t bytes, size_t at,
                               void *dest, size_t n, size_t cap) {
    bool map = dest == controller;
#ifdef DOTR_DUEL_PORTRAIT_ROWS
    if(!strcmp(path, "/cd/UI/DECKFACE.PVR")) {
        const unsigned half = dest != face_tex;
        CHECK(bytes == 2867200 && at == (half ? 698u : 683u)*4096 && n == 4096);
        CHECK(dest == face_tex + 4096*half && cap == 8192 - 4096*half);
        *r = (dotr_vram_read_t){.request=(void *)(faces + half*4096), .bytes=n, .destination=dest};
        return 0;
    }
#endif
    CHECK(map || dest == atlas);
    CHECK(!strcmp(path, map ? "/cd/UI/MAPLEPAD.PVR" : "/cd/UI/LESSON.PVR"));
    CHECK(!at && bytes == n && n == cap && n == (map ? sizeof(controller) : sizeof(atlas)));
    *r = (dotr_vram_read_t){.request=(void *)(map ? pad : pages), .bytes=n, .destination=dest};
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(!verify && r->request);
    if(pending) return -EAGAIN;
    memcpy(r->destination, r->request, r->bytes);
    if(corrupt) ((uint8_t *)r->destination)[r->bytes - 1] ^= 1;
    int status = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return status;
}

__attribute__((noinline)) void hud_result(void) { for(;;) {} }

int main(void) {
    enum { DECK, LESSON, BAD_TEXT, CANCEL, STALE, BAD_PAD, EFFECTS };
    for(unsigned mode=0; mode<=EFFECTS; ++mode) {
        bool deck = mode == DECK;
        hud = (dotr_duel_window_media_t){.generation=1, .medium=3, .with_panels=true,
            .with_banner_font=true, .deck_font=deck, .with_bases=!deck, .with_effects=mode == EFFECTS,
            .assets={.phase=READY, .medium=3, .generation=1}};
        releases = corrupt = 0;
        dotr_duel_window_view_t view;
        hud.chunk = banner_font_chunk(&hud) + 1;
        for(unsigned i=0; i<(deck ? 1u : 2u); ++i) {
            direct_chunk_t part = direct_chunk(&hud);
            CHECK(part.surface == (i ? &hud.lesson : &hud.controller));
            CHECK(dotr_duel_window_media_poll(&hud, 3, staged_verify) == -EAGAIN);
            pending = 1;
            CHECK(dotr_duel_window_media_poll(&hud, 3, staged_verify) == -EAGAIN);
            CHECK(dotr_duel_window_media_acquire(&hud, 3, &view) == -EAGAIN);
            if(i && (mode == CANCEL || mode == STALE)) {
                if(mode == STALE) {
                    CHECK(dotr_duel_window_media_poll(&hud, 4, staged_verify) == -ESTALE);
                    CHECK(dotr_duel_window_media_acquire(&hud, 3, &view) == -ESTALE);
                }
                CHECK(dotr_duel_window_media_close(&hud) == -EAGAIN && !releases);
                pending = 0;
                break;
            }
            pending = 0;
            if((i && mode == BAD_TEXT) || mode == BAD_PAD) {
                corrupt = 1;
                CHECK(dotr_duel_window_media_poll(&hud, 3, staged_verify) == -EBADMSG);
                CHECK(dotr_duel_window_media_acquire(&hud, 3, &view) == -EBADMSG);
                break;
            }
            int expected = deck || (i && mode != EFFECTS) ? 0 : -EAGAIN;
            CHECK(dotr_duel_window_media_poll(&hud, 3, staged_verify) == expected);
        }
        if(mode == EFFECTS) {
            CHECK(hud.chunk == effects_first_chunk(&hud) && !direct_chunk(&hud).extent);
            CHECK(dotr_duel_window_media_acquire(&hud, 3, &view) == -EAGAIN);
        }
        if(mode == DECK || mode == LESSON) {
            CHECK(!dotr_duel_window_media_acquire(&hud, 3, &view));
            CHECK(dotr_duel_window_media_close(&hud) == -EAGAIN && !releases);
            CHECK(!dotr_duel_windows_release(&hud.assets, view.generation));
        }
        CHECK(!dotr_duel_window_media_close(&hud) && releases == (deck || mode == BAD_PAD ? 1u : 2u));
    }
#ifdef DOTR_DUEL_PORTRAIT_ROWS
    static const dotr_duel_hud_chunk_t dummy;
    const dotr_practice_palette_t profile = {.leaders={60,0}, .hud=&dummy};
    const int16_t pairs[][2] = {{60,0}, {58,0}, {60,21}, {-1,0}, {0,699}, {683,698}};
    hud = (dotr_duel_window_media_t){0};
    for(unsigned i=0; i<5; ++i) {
        CHECK(dotr_duel_window_media_begin_practice(&hud,3,0,32,33,pairs[i],&profile) ==
              (i < 3 ? 0 : -ENOENT));
        CHECK(!hud.portrait_part && !!hud.later_portraits == (i == 1 || i == 2));
        CHECK(!dotr_duel_window_media_close(&hud));
    }
    for(unsigned mode=0; mode<3; ++mode) {
        dotr_duel_window_view_t view;
        releases = corrupt = 0;
        CHECK(!dotr_duel_window_media_begin_practice(&hud,3,0,32,33,pairs[5],&profile));
        hud.chunk = DOTR_DUEL_HUD_CHUNKS + DOTR_DUEL_PANEL_PORTRAITS;
        unsigned start = hud.chunk;
        CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EAGAIN);
        CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EAGAIN);
        CHECK(hud.chunk == start && hud.portrait_part == 2 && !hud.direct.request);
        CHECK(dotr_duel_window_media_acquire(&hud,3,&view) == -EAGAIN);
        CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EAGAIN);
        pending = 1;
        CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EAGAIN);
        if(mode == 2)
            CHECK(dotr_duel_window_media_close(&hud) == -EAGAIN && !releases);
        pending = 0;
        if(mode == 1) {
            corrupt = 1;
            CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EBADMSG);
            CHECK(dotr_duel_window_media_acquire(&hud,3,&view) == -EBADMSG);
        } else if(!mode) {
            CHECK(dotr_duel_window_media_poll(&hud,3,staged_verify) == -EAGAIN);
            CHECK(hud.chunk == start+1 && !hud.portrait_part && !memcmp(faces,face_tex,sizeof(face_tex)));
        }
        CHECK(!dotr_duel_window_media_close(&hud) && releases == 1 && !hud.portrait_part);
    }
#endif
    hud_result();
}
