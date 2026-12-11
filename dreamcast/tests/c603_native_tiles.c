/* Link with the selected renderer and the SH-4 batch transform. Only the
 * card media resolver is controlled. Inspect the actual retained TA bytes. */
#include "practice_c603.h"
#include <errno.h>
#include <string.h>

static unsigned checks, errors;
#define CHECK(e) do { ++checks; if (!(e)) ++errors; } while (0)
static _Alignas(32) unsigned char packets[32 + 64 * 4 * sizeof(pvr_vertex_t)];
static dotr_practice_c603_t capture;
static dotr_field_packet_buffer_t span;
static dotr_duel_effect_cards_t cards;
static float view[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static unsigned large;

int dotr_duel_capture_card_material(const void *source, const void *node, dotr_duel_card_material_t *out) {
    (void)source; (void)node; out->large = large; return 0;
}
static void begin(unsigned bytes, unsigned erase) {
    memset(&cards, 0, sizeof(cards));
    span = (dotr_field_packet_buffer_t){packets,bytes,0};
    CHECK(dotr_practice_c603_begin(&capture,&span,&cards,8.0f,12.0f)==0);
    dotr_practice_c603_card(NULL,&cards,erase);
}
__attribute__((noinline)) void dotr_c603_tiles_result(void) { __asm__ volatile(""); }
int main(void) {
    for(large=0;large<2;++large) for(unsigned erase=0;erase<2;++erase) {
        begin(sizeof(packets),erase);
        for(unsigned n=0;n<64;++n) {
            dotr_c603_tile8_t t={100+(float)n,50,17,2,32*(n%8),46*(n/8),erase?0:64};
            dotr_practice_c603_tile8(view,&t);
        }
        CHECK(dotr_practice_c603_finish(&capture,0)==0 && span.bytes==sizeof(packets));
        CHECK(cards.count==1 && cards.fragments && cards.offset==0);
        for(unsigned n=0;n<64;++n) for(unsigned i=0;i<4;++i) {
            const pvr_vertex_t *p=(const void *)(packets+32+(n*4+i)*sizeof(*p));
            const float us=large?1.0f/256:(120.0f/128)/256;
            const float vs=large?1.0f/512:(180.0f/256)/368;
            CHECK(p->flags==(i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
            CHECK(p->x==92+(int)n+(i&1?2:-2) && p->y==38+(i&2?-2:2) && p->z==1);
            CHECK(p->u==(32*(n%8)+(i&1?31.5f:0.5f))*us);
            CHECK(p->v==(46*(n/8)+(i&2?45.5f:0.5f))*vs);
            CHECK(p->argb==(erase?0xffffffu:0x80ffffffu));
        }
    }
    dotr_c603_tile8_t t={1,20,3,2,0,0,64};
    begin(sizeof(packets),0);
    dotr_practice_c603_tile8(view,&t); /* Left edge rejected. */
    CHECK(dotr_practice_c603_finish(&capture,0)==0 && !cards.count && !span.bytes);
    begin(sizeof(packets),0);
    view[15]=2;
    t.x=100.875f; t.y=50; t.z=17; t.half=2;
    dotr_practice_c603_tile8(view,&t);
    CHECK(dotr_practice_c603_finish(&capture,0)==0 && cards.fragments);
    const pvr_vertex_t *first=(const void *)(packets+32);
    CHECK(first->x==41.4375f && first->y==14 && first->z==0.5f);
    view[15]=1;
    begin(32+4*sizeof(pvr_vertex_t),0);
    t.x=20;
    dotr_practice_c603_tile8(view,&t);
    dotr_practice_c603_tile8(view,&t);
    CHECK(dotr_practice_c603_finish(&capture,0)==-ENOSPC && !cards.count && !span.bytes);
    begin(sizeof(packets),0);
    t.v=323;
    dotr_practice_c603_tile8(view,&t);
    CHECK(dotr_practice_c603_finish(&capture,0)==-ENOTSUP && !cards.count && !span.bytes);
    dotr_c603_tiles_result(); return errors!=0;
}
