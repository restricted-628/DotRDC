/* Actual frame, resident style/colour data and SDK header compiler.
 * Controlled window headers and retail system mode; no device submit. */
#include "deck_draw.h"
#include <errno.h>
#include <string.h>

static _Alignas(32) unsigned char packets[4096];

int hardware_sys_mode(int *region) { (void)region; return HW_TYPE_RETAIL; }
void __assert(const char *file, int line, const char *expr, const char *msg, const char *func) {
    (void)file; (void)line; (void)expr; (void)msg; (void)func;
    __asm__ volatile("trapa #0x20");
    __builtin_unreachable();
}

void check_deck_packets(const dotr_deck_frame_t *frame, void (*check)(int)) {
    dotr_deck_frame_t f = *frame;
    dotr_deck_materials_t m;
    dotr_deck_materials(&m);
    dotr_duel_icon_materials_t windows;
    memset(&windows.images[0],6,32);
    memset(&windows.images[1],7,32);
    dotr_field_packet_buffer_t b = {packets,223,0};
    check(dotr_deck_base_append(&m,&f,&b)==-ENOSPC && !b.bytes);
    b.capacity = sizeof(packets);
    check(!dotr_deck_base_append(&m,&f,&b) && b.bytes==224);
    const pvr_vertex_t *v = (const pvr_vertex_t *)(packets+32);
    check(v[0].x==0 && v[0].y==16 && v[0].argb==0xff402000u);
    check(v[3].x==320 && v[3].y==464 && v[3].argb==0xffa06000u);
    check(v[5].x==640 && v[5].argb==v[0].argb && v[5].flags==PVR_CMD_VERTEX_EOL);

    /* Base + row gradient + one header and eight border strips. */
    b.capacity = 224+224+32+8*128-1;
    check(dotr_deck_row_begin(&m,&windows,&f,1,0,&b)==-ENOSPC && b.bytes==224);
    b.capacity++;
    check(!dotr_deck_row_begin(&m,&windows,&f,1,0,&b) && b.bytes==b.capacity);
    v = (const pvr_vertex_t *)(packets+256);
    check(v[0].x==328 && v[0].y==128 && v[0].argb==0xff402060u);
    check(v[5].x==632 && v[5].y==182 && v[5].flags==PVR_CMD_VERTEX_EOL);
    check(!memcmp(packets+448,&windows.images[1],32));
    v = (const pvr_vertex_t *)(packets+480);
    check(v[0].argb==0xffffffffu && v[0].u==64/256.f && v[0].v==56/256.f);
    check(v[4].x==340 && v[7].x==620 && v[7].u==84/256.f);
    check(v[31].x==632 && v[31].y==182 && v[31].flags==PVR_CMD_VERTEX_EOL);
    check(!dotr_deck_row_end(&m,&f,1,0,&b) && b.bytes==b.capacity);
    check(!memcmp(frame,&f,sizeof(f)));

    b.bytes=0;
    b.capacity=sizeof(packets);
    check(!dotr_deck_row_begin(&m,&windows,&f,0,4,&b) && b.bytes==1280);
    v = (const pvr_vertex_t *)(packets+256);
    check(v[0].argb==0xff606060u && v[0].x==8 && v[0].y==344);
    f.columns[0].cards[4].dim=true;
    b.capacity=b.bytes+479;
    check(dotr_deck_row_end(&m,&f,0,4,&b)==-ENOSPC && b.bytes==1280);
    b.capacity++;
    check(!dotr_deck_row_end(&m,&f,0,4,&b) && b.bytes==1760);
    check(!memcmp(packets+1280,&m.invert,32) && !memcmp(packets+1440,&m.add,32));
    check(!memcmp(packets+1280,packets+1600,160));
    v = (const pvr_vertex_t *)(packets+1472);
    check(v[3].argb==0xff404040u && v[3].x==312 && v[3].y==398);

    b.bytes=0;
    f.columns[0].cards[0].color=-1;
    check(!dotr_deck_row_begin(&m,&windows,&f,0,0,&b) && b.bytes==1056);
    f.columns[0].x=-304;
    b.bytes=0;
    check(!dotr_deck_row_begin(&m,&windows,&f,0,0,&b) && !b.bytes);
    f.columns[0].x=-152;
    check(!dotr_deck_row_begin(&m,&windows,&f,0,0,&b) && b.bytes==32+5*128);
    v = (const pvr_vertex_t *)(packets+32);
    check(v[0].x==0 && v[0].u==80/256.f && v[1].x==140);
    check(dotr_deck_row_begin(&m,&windows,&f,2,0,&b)==-EINVAL);
    check(dotr_deck_row_end(&m,&f,0,5,&b)==-EINVAL);
    b.bytes=1;
    check(dotr_deck_base_append(&m,&f,&b)==-EINVAL);
}
