#include "practice_stage_frame.h"
#include <errno.h>
#include <string.h>

static _Alignas(32) uint8_t arena[1024 * 1024];
static dotr_practice_stage_frame_t frame;
static dotr_practice_model_work_t scratch;
static dotr_practice_draw_view_t camera;
static unsigned op_size, pt_size, cached, releases;
volatile unsigned checks, errors;
#define CHECK(x) do { ++checks; if(!(x)) ++errors; } while(0)

int dotr_practice_capture_tint_stage(const dotr_practice_opaque_stage_t *stage,
    const dotr_practice_draw_view_t *view, dotr_practice_model_work_t *work,
    dotr_field_packet_buffer_t *op, dotr_field_packet_buffer_t *pt,
    uint8_t fog[4], dotr_practice_selected_tile_t *tile,
    dotr_practice_stage_cache_t *cache, dotr_practice_base_loan_t *loan) {
    (void)stage; (void)view; (void)work; (void)fog; (void)tile; (void)cache;
    if(op_size > op->capacity || pt_size > pt->capacity) return -ENOSPC;
    if(cached) {
        loan->owner = (void *)arena;
        loan->packets.opaque.bytes = op_size;
        loan->packets.cutout.bytes = pt_size;
    } else {
        op->bytes = op_size;
        pt->bytes = pt_size;
        for(unsigned i=0; i<pt_size; i+=32)
            ((uint8_t *)pt->packets)[i] = (uint8_t)(i/32);
    }
    return 0;
}
void dotr_practice_base_release(dotr_practice_base_loan_t *loan) {
    if(loan->owner) ++releases;
    memset(loan, 0, sizeof(*loan));
}
int dotr_practice_tile_tint_append(const dotr_practice_selected_tile_t *tile,
                                   dotr_field_packet_buffer_t *field) {
    (void)tile;
    if(field->capacity - field->bytes < 32) return -ENOSPC;
    field->bytes += 32;
    return 0;
}

static int capture(unsigned field, unsigned gap) {
    const dotr_practice_scene_frame_t scene = {
        .generation=1, .stage=(void *)arena, .marks=(void *)arena, .walls=(void *)arena
    };
    const dotr_field_packet_buffer_t spans[DOTR_PRACTICE_STAGE_SPANS] = {
        [DOTR_WORLD_OPAQUE]={arena, 768*1024, 0},
        [DOTR_WORLD_SORTED_WORLD]={arena+768*1024, 112*1024, 0},
        [DOTR_WORLD_ORDERED_FIELD]={arena+880*1024, field, 0},
        [DOTR_WORLD_CUTOUT]={arena+880*1024+field+gap, 32768, 0},
    };
    return dotr_practice_stage_frame_capture_base(&frame,&scene,&camera,&scratch,spans);
}

static void hud_budget(void) {
    /* Pullback: 32,704 bytes already written when another quad is needed.
     * Reuse the field tail without touching actor packets or the join. */
    uint8_t *field = arena + 289760 + 112*1024;
    uint8_t *end = arena + 960*1024;
    uint8_t *original = arena + 992*1024;
    dotr_practice_stage_frame_t stage = {0};
    stage.spans[DOTR_WORLD_ORDERED_FIELD] =
        (dotr_field_packet_buffer_t){field, (size_t)(end-field), 221696};
    dotr_field_packet_buffer_t ui = {original, 32768, 0};
    dotr_practice_stage_lend_ui(&stage, &ui, 0);
    CHECK(ui.packets == original);
    stage.ready = true;
    for(unsigned join=0; join<=320; join+=320) {
        ui = (dotr_field_packet_buffer_t){original, 32768-join, 0};
        field[221695] = 0x43;
        *end = 0x17;
        original[32767] = 0x55;
        dotr_practice_stage_lend_ui(&stage, &ui, join);
        CHECK(ui.packets == field + 221696 && ui.bytes == 0);
        CHECK(ui.capacity >= 32704 + 160);
        CHECK((uint8_t *)ui.packets + ui.capacity + join == end);
        memset(ui.packets, 0x48, ui.capacity + join);
        CHECK(field[221695] == 0x43 && *end == 0x17 && original[32767] == 0x55);
    }
    stage.spans[DOTR_WORLD_ORDERED_FIELD].capacity = 221696 + 32768;
    ui = (dotr_field_packet_buffer_t){original, 32768, 0};
    dotr_practice_stage_lend_ui(&stage, &ui, 0);
    CHECK(ui.packets == original && ui.capacity == 32768);
    stage.spans[DOTR_WORLD_SORTED_WORLD] = (dotr_field_packet_buffer_t){arena, 112*1024, 32};
    ui.bytes = 32;
    dotr_practice_stage_lend_ui(&stage, &ui, 0);
    CHECK(ui.packets == original && ui.bytes == 32);
    ui.bytes = 0;
    dotr_practice_stage_lend_ui(&stage, &ui, 0);
    CHECK(ui.packets == arena + 32 && ui.capacity == 112*1024-32);
}

__attribute__((noinline)) void stage_done(void) { __asm__ volatile(""); }
int main(void) {
    hud_budget();
    const unsigned sizes[] = {0, 32768, 32800, 156416, 183680};
    for(unsigned field=48*1024; field<=80*1024; field+=32*1024) {
        uint8_t *end = arena+912*1024+field;
        for(cached=0; cached<=1; ++cached) {
            for(unsigned n=0; n<sizeof(sizes)/sizeof(*sizes); ++n) {
                pt_size = sizes[n];
                op_size = 342528;
                *end = 0x71;
                CHECK(!capture(field,0));
                const dotr_field_packet_buffer_t *op=&frame.spans[DOTR_WORLD_OPAQUE],
                    *tr=&frame.spans[DOTR_WORLD_SORTED_WORLD], *pt=&frame.spans[DOTR_WORLD_CUTOUT],
                    *ordered=&frame.spans[DOTR_WORLD_ORDERED_FIELD];
                CHECK((uint8_t *)op->packets+op->capacity == tr->packets);
                CHECK((uint8_t *)tr->packets+tr->capacity == ordered->packets);
                CHECK((uint8_t *)ordered->packets+ordered->capacity == pt->packets);
                CHECK((uint8_t *)pt->packets+pt->capacity+(cached?pt_size:0) == end);
                CHECK(tr->capacity == 112*1024 && ordered->capacity == field && ordered->bytes == 32);
                CHECK(pt->bytes == (cached?0:pt_size) && *end == 0x71);
                if(cached && pt_size >= 32768)
                    CHECK(pt->capacity == 0 && pt->packets == end-pt_size);
                for(unsigned i=0; i<pt->bytes; i+=32)
                    CHECK(((uint8_t *)pt->packets)[i] == (uint8_t)(i/32));
                CHECK(!dotr_practice_stage_frame_retire(&frame,false));
            }
            op_size = 768*1024;
            pt_size = 32800;
            CHECK(capture(field,0) == -ENOSPC && !frame.generation && !frame.base.owner);
            CHECK(capture(field,32) == -ENOSPC && !frame.generation);
        }
    }
    CHECK(releases == 12);
    stage_done();
    return errors != 0;
}
