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

#ifdef DECK_CONTENT_CHECK
#include "name_oracle.h"
#include "duel_player_panel_draw.h"
#include "practice_lesson.h"

static _Alignas(32) uint8_t rows[32768];
static dotr_deck_materials_t solids;
static dotr_duel_icon_materials_t icons;
static dotr_deck_text_t text;
volatile unsigned deck_peak;

static void check_lesson_prompts(void (*check)(int)) {
    static const dotr_practice_lesson_t owner={0};
    dotr_duel_panel_materials_t hud={0};
    memset(&hud.guide_buttons,0xab,32);
    unsigned total=0;
    for(unsigned id=0x9dc;id<=0xb0b;++id) {
        dotr_practice_after_t page={.dialog=DOTR_PRACTICE_TUTORIAL,.brightness=128,
                                    .message=id,.y=-144};
        dotr_field_packet_buffer_t b={rows,sizeof(rows),0};
        int ok=!dotr_practice_lesson_append(&owner,&page,&b,&hud);
        unsigned count=0, expected=0;
        switch(id) {
            case 2530: expected=98; break;
            case 2533: case 2545: case 2547: case 2552: case 2555: case 2614: expected=58; break;
            case 2546: expected=78; break;
            case 2560: expected=218; break;
            case 2608: expected=138; break;
            case 2613: expected=158; break;
            case 2628: expected=138; break;
        }
        for(size_t at=0;at+160<=b.bytes;at+=32) {
            if(memcmp(rows+at,&hud.guide_buttons,32)) continue;
            const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+at+32);
            ok &= v->u*256==expected && v->v*128==100 && v->x>=0 && v[3].x<=640 &&
                  v->y>=16 && v[3].y<=464 && v[3].flags==PVR_CMD_VERTEX_EOL;
            ++count;
            if(id==2628) expected=count==1 ? 158 : 218;
        }
        check(ok && count==(id==2628 ? 3u : !!expected));
        total+=count;
    }
    check(total==14);
}

/* Decode actual guide UVs, including two triggers under one PVR header. */
static void check_prompts(const dotr_deck_frame_t *frame, void (*check)(int)) {
    const struct {
        unsigned mode, held, count, u[6];
    } scenes[] = {
        {3,0,6,{58,98,118,218,78,218}},
        {2,1,6,{218,138,158,242,98,118}},
        {4,1,4,{218,138,158,242}},
        {5,1,4,{218,138,158,242}},
        {0,1,3,{218,138,158}},
        {0,0,3,{58,78,218}},
        {9,1,0,{0}},
    };
    dotr_duel_panel_materials_t hud={0};
    memset(&hud.guide_buttons,0xab,32);
    dotr_deck_frame_t f=*frame;
    for(unsigned i=0;i<sizeof(scenes)/sizeof(*scenes);++i) {
        f.mode=scenes[i].mode;
        f.shortcuts=scenes[i].held;
        f.show_hints=!f.shortcuts;
        size_t used=0;
        check(!dotr_deck_hints_append(&hud,&f,rows,sizeof(rows),&used));
        unsigned n=0;
        int guide=0, match=1;
        for(size_t pos=0;pos<used;) {
            const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+pos);
            if(v->flags!=PVR_CMD_VERTEX) {
                guide=!memcmp(v,&hud.guide_buttons,32);
                pos+=32;
                continue;
            }
            if(guide) {
                if(n>=scenes[i].count || v->u*256!=scenes[i].u[n] ||
                   v->v*128!=(scenes[i].u[n]==242 ? 0 : 100))
                    match=0;
                ++n;
            }
            pos+=128;
        }
        check(match && n==scenes[i].count && ((used==0)==(n==0)));
    }
    size_t used=32;
    f.mode=3;
    check(dotr_deck_hints_append(&hud,&f,rows,320,&used)==-ENOSPC && used==32);
    f.columns[0].visible=false;
    check(!dotr_deck_hints_append(&hud,&f,rows,sizeof(rows),&used) && used==32);
}

static void check_variants(const dotr_deck_frame_t *frame, void (*check)(int)) {
    check_lesson_prompts(check);
    check_prompts(frame,check);
    /* Sharing the recipes must leave the HUD on its original single layer. */
    dotr_duel_panel_materials_t hud={0};
    dotr_duel_card_info_t banner={.kind=DOTR_DUEL_INFO_CARD, .name_message=320+22,
                                 .type_message=-1,.rank_message=-1};
    size_t used=0;
    check(dotr_duel_banner_text_append(&hud,&banner,rows,sizeof(rows),&used)==-ENOENT);
    hud.banner_font_bound=true;
    memset(&hud.banner_font,0x88,32);
    check(!dotr_duel_banner_text_append(&hud,&banner,rows,sizeof(rows),&used));
    check(used==32+128*42 && !memcmp(rows,&hud.banner_font,32));
    const pvr_vertex_t *last=(const pvr_vertex_t *)(rows+used-32);
    check(last->x==342 && last->y==44);
    dotr_deck_frame_t f=*frame;
    dotr_deck_card_t *card=&f.columns[0].cards[1];
    card->fresh=false;
    card->dim=true;
    card->rank=12;
    size_t bytes=0;
    check(!dotr_deck_content_append(&icons,&text,card,2,8,112,f.depth,rows,sizeof(rows),&bytes));
    const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+32);
    /* Two spaces, then centered five-pixel '1'. */
    check(v->x==36 && v->y==135 && v->u==208.5f/256);
    check(rows[160]==7);
    v=(const pvr_vertex_t *)(rows+192);
    check(v[0].x==48 && v[0].y==131 && v[0].u==192.5f/256);
    check(v[4].x==64 && v[4].y==131 && v[8].x==48 && v[12].y==147);

    /* Card 2 has an eight-pixel glyph in a nine-pixel cell. */
    bytes=0;
    check(!dotr_deck_content_append(&icons,&text,&f.columns[0].cards[2],2,8,112,
                                    f.depth,rows,sizeof(rows),&bytes));
    check(((const pvr_vertex_t *)(rows+32))->x==34.5f);
    card->fresh=true;
    card->leader=true;
    card->color=6;
    bytes=0;
    check(!dotr_deck_content_append(&icons,&text,card,2,8,112,f.depth,rows,sizeof(rows),&bytes));
    v=(const pvr_vertex_t *)(rows+32);
    check(v->x==16 && v->u==96.5f/256 && v->v==32.5f/256);
    v=(const pvr_vertex_t *)(rows+736);
    check(v[8].x==108 && v[8].y==165 && v[8].u==33.5f/256);
    check(v[48].x==271 && v[48].y==144 && v[48].u==176.5f/256);
    card->leader=false;
    card->color=11;
    dotr_field_packet_buffer_t b={rows,sizeof(rows),32};
    check(dotr_deck_row_append(&solids,&icons,NULL,&f,0,1,&b)==-ENOENT && b.bytes==32);
    check(!dotr_deck_row_append(&solids,&icons,&text,&f,0,1,&b));
    const size_t full=b.bytes;
    check(!memcmp(rows+full-480,&solids.invert,32));
    b.capacity=full-1;
    b.bytes=32;
    check(dotr_deck_row_append(&solids,&icons,&text,&f,0,1,&b)==-ENOSPC && b.bytes==32);
    b.capacity=full;
    check(!dotr_deck_row_append(&solids,&icons,&text,&f,0,1,&b) && b.bytes==full);
    b.bytes=32;
    card->rank=13;
    check(dotr_deck_row_append(&solids,&icons,&text,&f,0,1,&b)==-EBADMSG && b.bytes==32);
    card->rank=1;
    card->copies[2]=10;
    check(dotr_deck_row_append(&solids,&icons,&text,&f,0,1,&b)==-ERANGE && b.bytes==32);
}

void check_deck_catalogue(const dotr_deck_frame_t *frame, unsigned first, void (*check)(int)) {
    if(!first) {
        dotr_deck_materials(&solids);
        memset(&icons.images[0],6,32);
        memset(&icons.images[1],7,32);
        pvr_txr_surface_t font = {
            .vram=(pvr_ptr_t)0xa4100000, .capacity=32768, .byte_size=32768,
            .layout=PVR_TXR_SURFACE_TWIDDLED, .format=PVR_TXR_SURFACE_PAL4BPP,
            .width=256, .height=256,
        };
        check(dotr_deck_text_bind(&text,&font,62)==-EINVAL && !text.bound);
        font.capacity--;
        check(dotr_deck_text_bind(&text,&font,61)==-EBADMSG && !text.bound);
        font.capacity++;
        check(!dotr_deck_text_bind(&text,&font,61) && text.bound);
        check(text.palettes[0][15]==0xbf000000u && text.palettes[1][15]==0xff7f7f7fu);
        check(text.palettes[2][15]==0xffffffffu && text.palettes[2][8]==0xff3f3f3fu);
        check(memcmp(text.headers,text.headers+1,32) && memcmp(text.headers+1,text.headers+2,32));
        check_variants(frame,check);
    }
    for(unsigned j=0;j<5;++j) {
        unsigned id=first+j;
        dotr_field_packet_buffer_t b={rows,sizeof(rows),32};
        memset(rows,0x44,32);
        int rc=dotr_deck_row_append(&solids,&icons,&text,frame,0,j,&b);
        check(!rc && rows[0]==0x44 && !(b.bytes&31));
        if(id==671 || id>=854) {
            check(b.bytes==32+1056);
            continue;
        }
        if(rc) continue;
        if(b.bytes-32>deck_peak) deck_peak=b.bytes-32;
        const dotr_deck_card_t *card=&frame->columns[0].cards[j];
        const unsigned count=names[id][0], width=names[id][1];
        const unsigned layer=32+count*128;
        const unsigned tail=card->dim ? 480 : 0;
        check(b.bytes>=32+tail+3*layer && count>0);
        if(!count || b.bytes<32+tail+3*layer) continue;
        const uint8_t *start=rows+b.bytes-tail-3*layer;
        const unsigned span=width>168 ? (unsigned)(width*(168.0f/width)) : width;
        for(int i=0;i<3;++i) {
            const pvr_vertex_t *v=(const pvr_vertex_t *)(start+i*layer+32);
            check(!memcmp(start+i*layer,&text.headers[i],32));
            check(v[0].x==86-i && v[0].y==137+j*54-i);
            const float end=v[4*count-1].x;
            check(end>=86-i+span-0.001f && end<=86-i+span+0.001f);
        }
    }
}
#endif
