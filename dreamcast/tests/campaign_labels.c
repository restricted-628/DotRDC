/* Production choice reader, captions, label binder and KOS texture layout.
 * Only the medium, VRAM addresses and PVR submission are controlled. */
#include "../graphics/campaign_opening_world.c"
#include "dreamcast/campaign_effect_draw.h"
#include <errno.h>
#include <string.h>

extern const uint8_t captions[];
extern uint8_t labels[];
extern const uint8_t opening_page[];
/* This fixture requests only prebuilt pages. Reject any live glyph upload. */
const uint8_t gSzMsgImage[369 * 242] = {0};
static _Alignas(32) unsigned char state_storage[1024];
static bool retained, allocated;
static unsigned sparks, ribbons, tiles, fonts, windows, fail_at;
static unsigned allocs, frees, reads, compiled, start, dialogue;
static bool waiting, busy;
volatile unsigned checks, failures, first;
#define CHECK(x) do { ++checks; if(!(x) && !failures++) first = __LINE__; } while(0)

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
pvr_ptr_t pvr_mem_malloc(size_t bytes) {
    const unsigned sizes[] = {2048, 4096, 8192, 10240, 8192, 32768, 16384};
    CHECK(allocs < 7 && bytes == sizes[allocs]);
    return (pvr_ptr_t)(0xa4010000u + 0x8000u * allocs++);
}
void pvr_mem_free(pvr_ptr_t p) {
    CHECK(p && !world.choice.direct.request);
    if((uintptr_t)p < 0xa4030000u)
        CHECK(!world.choice.leases[0] && !world.choice.leases[1] && !world.choice.leases[2]);
    ++frees;
}
int dotr_vram_read_range_begin(dotr_vram_read_t *r, const char *path, size_t file, size_t off,
                               void *dest, size_t n, size_t cap) {
    CHECK(!r->request && reads < 7 && cap == n && off+n <= file);
    CHECK((uintptr_t)dest == 0xa4010000u + 0x8000u * reads);
    if(reads < 3) {
        CHECK(!strcmp(path, "/cd/UI/POSTDIAL.AFS") && off+n <= 32768);
    } else if(reads == 3) {
        CHECK(!strcmp(path, "/cd/UI/CAMLABEL.PVR") && !off && n == 10240 && file == n);
        if(busy) return -EBUSY;
    } else {
        CHECK(!strcmp(path, "/cd/UI/CAMDIAL.AFS") && off >= 4096 && off+n <= 61440);
    }
    *r = (dotr_vram_read_t){.request=dest, .bytes=n,
        .destination=(void *)(reads >= 4 ? opening_page+(off-4096) : reads == 3 ? labels : captions+off)};
    ++reads;
    return 0;
}
void dotr_vram_read_cancel(dotr_vram_read_t *r) { CHECK(r->request); r->cancelled = 1; }
int dotr_vram_read_poll(dotr_vram_read_t *r, dotr_vram_verify_t verify) {
    CHECK(r->request && !verify);
    if(waiting) return -EAGAIN;
    int status = r->cancelled ? -ECANCELED : 0;
    *r = (dotr_vram_read_t){0};
    return status;
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx, pvr_list_t list, int format, int w, int h,
                      pvr_ptr_t addr, pvr_filter_mode_t filter) {
    CHECK(list == PVR_LIST_TR_POLY && filter == PVR_FILTER_NONE);
    if(compiled == 6) {
        CHECK(format == PVR_TXRFMT_ARGB4444 && w == 64 && h == 32);
        CHECK((uintptr_t)addr == (uintptr_t)world.choice.labels + 5632);
    } else
        CHECK((unsigned)format == (PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(compiled == 5 ? 61 : 63)));
    if(compiled < 2 || compiled == 5) {
        unsigned off = compiled == 0 ? 0 : compiled == 1 ? 4096 : 5120;
        CHECK((uintptr_t)addr == (uintptr_t)world.choice.labels + off);
        CHECK(h == 32 && w == (compiled == 0 ? 256 : compiled == 1 ? 64 : 32));
    }
    memset(ctx, 0, sizeof(*ctx));
}
void pvr_poly_compile(pvr_poly_hdr_t *dst, const pvr_poly_cxt_t *ctx) {
    CHECK(ctx->txr.env == PVR_TXRENV_MODULATEALPHA && ctx->txr.uv_clamp == PVR_UVCLAMP_UV);
    memset(dst, 0, sizeof(*dst));
    ++compiled;
}
void *__wrap_aligned_alloc(size_t align, size_t size) {
    CHECK(!allocated && align == 32 && size <= sizeof(state_storage));
    if(allocated || size > sizeof(state_storage)) return NULL;
    allocated = true;
    return state_storage;
}
void __wrap_free(void *p) { CHECK(allocated && p == state_storage); allocated = false; }
int __wrap_pvr_txr_surface_upload_part(const pvr_txr_surface_t *s, size_t off, const void *src,
                                       size_t n, pvr_txr_transfer_t kind) {
    (void)s; (void)off; (void)src; (void)n; (void)kind;
    CHECK(0); return -1;
}
bool dotr_native_world_palette_retained(void) { return retained; }
int dotr_campaign_stone_scene_activate(const dotr_campaign_stone_scene_t *scene,
                                       uint32_t lease, bool keep) {
    CHECK(scene == &world.stone.scene && keep == retained);
    return lease == 7 ? 0 : -ESTALE;
}
void pvr_set_pal_format(pvr_palfmt_t f) { CHECK(f == PVR_PAL_ARGB8888); }
int pvr_set_pal_entries(uint32_t pos, const uint32_t *colors, size_t n) {
    if(pos == fail_at) { errno = EIO; return -1; }
    if(pos == 174) { CHECK(n == 76); ++sparks; }
    else if(pos == 256) { CHECK(n == 512); ++windows; }
    else if(pos == 768 && n == 233) ++ribbons;
    else if(pos == 768 && n == 208) ++tiles;
    else if(pos == 61*16) { CHECK(n == 16); ++start; }
    else if(pos == 62*16) { CHECK(n == 16); ++fonts; }
    else { CHECK(pos == 63*16 && n == 16 && colors == world.choice.font.colors); ++dialogue; }
    return 0;
}

static void replay(uint32_t choice) {
    static opening_frame_t frame;
    uint32_t wrong[16] = {1};
    dotr_campaign_font_t bad = {.bank = 63, .colors = wrong};
    CHECK(dotr_campaign_dialogue_begin(&world.dialogue, 1, &bad, world.staging,
                                       sizeof(world.staging), verify) == -EBADMSG && !allocated);
    CHECK(!dotr_campaign_dialogue_begin(&world.dialogue, 1, &world.choice.font,
                                        world.staging, sizeof(world.staging), verify));
    dotr_campaign_dialogue_frame_t page = {.message = 2029, .count = 1};
    CHECK(dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &frame.dialogue) == -EAGAIN);
    CHECK(!dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &frame.dialogue));
    CHECK(frame.dialogue && reads == 5 && compiled == 8); /* No palette-sector read. */
    frame.choice = choice;
    frame.assets.stone.lease = 7;
    frame.assets.sparks = &world.stone.media.sparks;
    frame.assets.ribbon = &world.stone.media.ribbon;
    frame.effects = DOTR_OPENING_SAMPLES_SPARKS | DOTR_OPENING_SAMPLES_RIBBON;
    world.windows.assets.bank = 1;
    frame.windows = world.windows.assets.frames[0] = 9;
    world.name.tile_bank = 3;
    world.name.font_bank = 62;
    world.name.leases[0] = 8;
    dialogue = start = 0;
    retained = false;
    CHECK(!activate_palettes(&frame));
    retained = true;
    for(unsigned i = 0; i < 60; ++i) CHECK(!activate_palettes(&frame));
    CHECK(sparks == 1 && ribbons == 1 && windows == 1 && dialogue == 1 && !start);
    frame.choice = 0;
    CHECK(!activate_palettes(&frame) && dialogue == 1);
    frame.effects = 0;
    frame.name = 8;
    CHECK(!activate_palettes(&frame) && !world.ribbon_active && tiles == 1 && fonts == 1);
    CHECK(!activate_palettes(&frame) && tiles == 1 && fonts == 1);
    frame.name = 0;
    frame.effects = DOTR_OPENING_SAMPLES_RIBBON;
    fail_at = 768;
    CHECK(activate_palettes(&frame) == -EIO && !world.ribbon_active && !world.name.active);
    fail_at = 0;
    CHECK(!activate_palettes(&frame) && ribbons == 2);
    frame.effects = 0;
    frame.choice = choice;
    frame.after.choice.visible = true;
    CHECK(!activate_palettes(&frame) && start == 1 && !world.ribbon_active);
    CHECK(!activate_palettes(&frame) && start == 1 && dialogue == 1);
    frame.after.choice.visible = false;
    frame.effects = DOTR_OPENING_SAMPLES_RIBBON;
    CHECK(!activate_palettes(&frame) && ribbons == 3 && !world.choice.start_active);
    retained = false;
    frame.effects = DOTR_OPENING_SAMPLES_SPARKS;
    frame.after.choice.visible = true;
    CHECK(!activate_palettes(&frame) && sparks == 2 && windows == 2 && start == 2 && dialogue == 2);
    retained = true;
    uint32_t extra = 0;
    page.next_message = 2030;
    CHECK(!dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &extra));
    CHECK(reads == 6 && compiled == 8);
    CHECK(!dotr_campaign_dialogue_release(&world.dialogue, extra));
    waiting = true;
    CHECK(!dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &extra));
    CHECK(!dotr_campaign_dialogue_release(&world.dialogue, extra));
    CHECK(reads == 6 && !frees);
    waiting = false;
    CHECK(!dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &extra));
    CHECK(!dotr_campaign_dialogue_release(&world.dialogue, extra) && compiled == 9);
    page.message = 2030;
    page.next_message = 2031;
    CHECK(!dotr_campaign_dialogue_acquire(&world.dialogue, 1, &page, &extra));
    CHECK(reads == 7 && compiled == 9 && !frees);
    waiting = true;
    CHECK(dotr_campaign_dialogue_close(&world.dialogue) == -EAGAIN && !frees);
    waiting = false;
    CHECK(!dotr_campaign_dialogue_release(&world.dialogue, extra));
    CHECK(dotr_campaign_dialogue_close(&world.dialogue) == -EAGAIN && allocated);
    CHECK(!dotr_campaign_dialogue_release(&world.dialogue, frame.dialogue));
    CHECK(activate_palettes(&frame) == -ESTALE);
    CHECK(!dotr_campaign_dialogue_close(&world.dialogue) && !allocated && frees == 3);
}

static unsigned slots;
int dotr_campaign_effects_draw(const dotr_campaign_effect_capture_t *capture) {
    for(unsigned i=0;i<slots;++i) {
        int rc=capture->before(capture->context,i,400);
        if(rc) return rc;
        dotr_c400_quad_t q={.brightness=128,.opacity=100,
            .x={-500,500,-500,500},.y={-400,-400,400,400}};
        dotr_campaign_c400_append_quad(&q); /* surrounding the viewport */
        for(unsigned j=0;j<4;++j) q.x[j]=321;
        dotr_campaign_c400_append_quad(&q); /* entirely outside */
        for(unsigned j=0;j<4;++j) q.x[j]=i*20+j;
        dotr_campaign_c400_append_quad(&q);
        rc=capture->after(capture->context,i,400,0);
        if(rc) return rc;
    }
    return 0;
}

static void cloud_packets(void) {
    static _Alignas(32) pvr_vertex_t storage[32];
    static dotr_campaign_sparks_t asset;
    asset.surface.vram=(pvr_ptr_t)0xa4010000u;
    dotr_campaign_opening_view_t assets={.sparks=&asset};
    for(slots=1;slots<=2;++slots) {
        for(unsigned prefix=0;prefix<=10;prefix+=5) {
            memset(storage,0x33,sizeof storage);
            dotr_field_packet_buffer_t span={storage,sizeof storage,32*prefix};
            unsigned used=0;
            CHECK(!dotr_campaign_opening_effects(&assets,0,0,&span,&used));
            CHECK(used==DOTR_OPENING_SAMPLES_SPARKS && span.bytes==32*(prefix+slots*9));
            CHECK((uint8_t *)span.packets+span.capacity==(uint8_t *)(storage+32));
            pvr_vertex_t *out=span.packets;
            for(unsigned i=0;i<prefix;++i) CHECK(out[i].flags==0x33333333u);
            for(unsigned i=0;i<slots;++i) {
                CHECK(out[prefix+9*i+1].x==320+i*20);
                CHECK(out[prefix+9*i+5].x==-180);
            }
        }
    }
}

__attribute__((noinline)) void label_result(void) { for(;;) {} }

int main(void) {
    cloud_packets();
    uint32_t previous = 0;
    for(unsigned mode = 0; mode < 6; ++mode) {
        const dotr_campaign_choice_materials_t *view;
        uint32_t lease[4];
        reads = compiled = start = dialogue = allocs = frees = 0;
        CHECK(!dotr_campaign_choice_media_begin(&world.choice, mode == 1 ? 0x276a : 0x2742, 1, 63, 61));
        for(unsigned i = 0; i < 6; ++i)
            CHECK(dotr_campaign_choice_media_poll(&world.choice, 1) == -EAGAIN);
        busy = true;
        CHECK(dotr_campaign_choice_media_poll(&world.choice, 1) == -EAGAIN && allocs == 4 && reads == 3);
        busy = false;
        CHECK(dotr_campaign_choice_media_poll(&world.choice, 1) == -EAGAIN && reads == 4);
        waiting = true;
        CHECK(dotr_campaign_choice_media_poll(&world.choice, 1) == -EAGAIN && !compiled);
        CHECK(dotr_campaign_choice_media_acquire(&world.choice, 1, &view, lease) == -EAGAIN);
        if(mode >= 4) {
            if(mode == 5) CHECK(dotr_campaign_choice_media_poll(&world.choice, 2) == -ESTALE);
            CHECK(dotr_campaign_choice_media_close(&world.choice) == -EAGAIN && !frees && world.choice.direct.cancelled);
            waiting = false;
        } else if(mode >= 2) {
            waiting = false;
            unsigned bad = mode == 2 ? 9727 : 10239;
            labels[bad] ^= 1;
            CHECK(dotr_campaign_choice_media_poll(&world.choice, 1) == -EBADMSG && !compiled);
            labels[bad] ^= 1;
            CHECK(dotr_campaign_choice_media_acquire(&world.choice, 1, &view, lease) == -EBADMSG);
        } else {
            waiting = false;
            CHECK(!dotr_campaign_choice_media_poll(&world.choice, 1) && compiled == 7);
            CHECK(world.choice.speakers[0].text_width == 168 && world.choice.speakers[1].text_width == 48);
            _Alignas(32) pvr_vertex_t packets[5];
            dotr_field_packet_buffer_t buffer = {packets, sizeof(packets), 0};
            dotr_duel_window_icon_t prompt = {.x=600, .y=408};
            CHECK(!dotr_campaign_prompt_append(&world.choice.materials, &prompt, &buffer) && !buffer.bytes);
            prompt.width = 16;
            CHECK(!dotr_campaign_prompt_append(&world.choice.materials, &prompt, &buffer));
            CHECK(buffer.bytes == sizeof(packets) && packets[1].x == 598 && packets[1].y == 422);
            CHECK(!packets[1].u && !packets[1].v && packets[4].u == 20.0f/64 && packets[4].v == 20.0f/32);
            CHECK(dotr_campaign_prompt_append(&world.choice.materials, &prompt, &buffer) == -ENOSPC);
            for(unsigned i = 0; i < 3; ++i)
                CHECK(!dotr_campaign_choice_media_acquire(&world.choice, 1, &view, lease+i) && lease[i] > previous);
            CHECK(dotr_campaign_choice_media_acquire(&world.choice, 1, &view, lease+3) == -EBUSY);
            CHECK(!dotr_campaign_choice_media_activate(&world.choice, lease[0], false) && !start && dialogue == 1);
            CHECK(!dotr_campaign_choice_media_activate(&world.choice, lease[1], true) && start == 1);
            CHECK(!dotr_campaign_choice_media_activate(&world.choice, lease[1], true) && start == 1);
            world.choice.start_active = false;
            CHECK(!dotr_campaign_choice_media_activate(&world.choice, lease[2], true) && start == 2);
            CHECK(dialogue == 1);
            if(mode == 0) replay(lease[0]);
            for(unsigned i = 0; i < 3; ++i) {
                CHECK(dotr_campaign_choice_media_close(&world.choice) == -EBUSY && frees == (mode == 0 ? 3 : 0));
                CHECK(!dotr_campaign_choice_media_release(&world.choice, lease[i]));
            }
            previous = lease[2];
            CHECK(dotr_campaign_choice_media_activate(&world.choice, previous, false) == -ESTALE);
        }
        CHECK(!dotr_campaign_choice_media_close(&world.choice) && frees == 4 + (mode == 0 ? 3 : 0));
    }
    label_result();
}
