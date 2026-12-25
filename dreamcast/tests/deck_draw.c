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
    dotr_terrain_grid_t grid = {.width = {42,0,0,0,0,0,42}};
    dotr_field_packet_buffer_t graph = {packets,415,0};
    check(dotr_terrain_bars_append(&m.solid,&grid,27,149,0xfffff8,packets,graph.capacity,&graph.bytes)==-ENOSPC && !graph.bytes);
    graph.capacity++;
    check(!dotr_terrain_bars_append(&m.solid,&grid,27,149,0xfffff8,packets,graph.capacity,&graph.bytes) && graph.bytes==416);
    const pvr_vertex_t *bars = (const pvr_vertex_t *)(packets+32);
    check(!memcmp(packets,&m.solid,32) && bars[0].x==27 && bars[0].y==165);
    check(bars[1].x==69 && bars[2].y==173 && bars[2].argb==0xff10e050u);
    check(bars[5].flags==PVR_CMD_VERTEX_EOL && bars[6].y==261 && bars[6].argb==0xffff0000u);
    check(bars[11].argb==0xff20c030u && bars[11].flags==PVR_CMD_VERTEX_EOL);
    grid.width[9]=85;
    check(dotr_terrain_bars_append(&m.solid,&grid,27,149,0xfffff8,packets,graph.capacity,&graph.bytes)==-ERANGE && graph.bytes==416);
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
#include "gallery_bank.h"
#include "slot_room.h"

static _Alignas(32) uint8_t rows[32768];
static dotr_deck_materials_t solids;
static dotr_duel_icon_materials_t icons;
static dotr_deck_text_t text;
volatile unsigned deck_peak;
volatile unsigned deck_bank_bytes;

/* Use the real generation pool, with controlled texture headers and palette sink. */
static dotr_duel_window_media_t media;
static dotr_gallery_bank_t bank;
static unsigned palette_writes;
static unsigned unpinned,attempts;
int pvr_txr_residency_unpin(pvr_txr_residency_t *cache,pvr_txr_residency_handle_t handle) {
    (void)cache; (void)handle;
    ++unpinned;
    return 0;
}
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    (void)s;
    return PVR_TXRFMT_VQ_ENABLE|PVR_TXRFMT_ARGB1555;
}
/* Alternate a pending and a ready row, recording which pins survive retry. */
int __wrap_dotr_picture_read(dotr_picture_frame_t *frame,unsigned row,
                             const uint32_t *checksums,dotr_picture_binding_t *pin) {
    (void)checksums;
    if(++attempts&1) return -EAGAIN;
    unsigned i=frame->count;
    if(i>=4 || row>=871) return -EINVAL;
    frame->surfaces[i].vram=(pvr_ptr_t)(0xa4100000+i*32768);
    *pin=frame->held[i]=(dotr_picture_binding_t){.row=row,.session=frame->session,
        .handle={.slot=i,.generation=1}};
    frame->count++;
    return 0;
}
void check_gallery_ghosts(dotr_duel_window_media_t *owner, void (*check)(int));

int dotr_duel_window_media_acquire_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                          dotr_duel_panel_frame_t *frame) {
    int rc=dotr_duel_windows_acquire(&owner->assets,medium,&frame->windows);
    if(!rc) frame->materials=&owner->panel_materials;
    return rc;
}

int dotr_duel_window_media_activate_panels(dotr_duel_window_media_t *owner,
                                           const dotr_duel_panel_frame_t *frame) {
    for(unsigned i=0;i<DOTR_DUEL_WINDOWS_FRAMES;++i)
        if(owner->assets.frames[i]==frame->windows.generation) return 0;
    return -ESTALE;
}

int pvr_set_pal_entries(uint32_t first, const uint32_t *values, size_t count) {
    if(first!=(48+palette_writes%DOTR_DECK_INKS)*16 || !values || count!=16 ||
       (palette_writes<3 && values!=bank.text.palettes[palette_writes])) return -1;
    ++palette_writes;
    return 0;
}

static void check_chrome(const dotr_deck_frame_t *frame, void (*check)(int)) {
    dotr_duel_panel_materials_t hud={.icons=icons,.portrait_rows={60,853}};
    memset(&hud.guide_buttons,0xab,32);
    memset(&hud.portraits,0xcd,32);
    dotr_deck_frame_t f=*frame;
    f.can_reincarnate=true;
    f.pulse=64;
    for(unsigned side=0;side<2;++side) {
        f.mode=side ? 4 : 3;
        for(unsigned i=0;i<21;++i) {
            bool footer=i==20;
            f.columns[side].sort=i%10;
            f.columns[side].secondary=i>=10;
            size_t used=0, retry=0;
            check(!dotr_deck_chrome_append(&hud,&f,side,footer,rows,sizeof(rows),&used) && used);
            unsigned guides=0, pics=0, mirrored=0, inversions=0;
            const unsigned keys[]={158,78,218};
            bool guide=false,pic=false,match=true;
            for(size_t at=0;at<used;) {
                const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+at);
                if(v->flags!=PVR_CMD_VERTEX) {
                    guide=!memcmp(v,&hud.guide_buttons,32);
                    pic=!memcmp(v,&hud.portraits,32);
                    at+=32;
                    continue;
                }
                if(v->x<0 || v->y<16 || v[3].x>640 || v[3].y>464) match=false;
                if(guide) {
                    if(guides>=3 || v->u*256!=(footer ? keys[guides] : 138)) match=false;
                    ++guides;
                }
                if(pic) {
                    if(v->x!=565 || v->y!=37 || v->u*2048!=1032 || v[3].u*2048!=1672) match=false;
                    ++pics;
                }
                if(v->x==(side ? 522 : 282) && v->y==85 && v->u>v[1].u) ++mirrored;
                if(v->y==110 && v[3].x-v->x==240) ++inversions;
                at+=128;
            }
            check(match && guides==(footer ? 2+side : 1) && pics==(!footer && side) && mirrored==!footer);
            check(inversions==(!footer && i>=10 ? 2 : 0) && !memcmp(&hud.icons,&icons,sizeof(icons)));
            check(used && dotr_deck_chrome_append(&hud,&f,side,footer,rows,used-1,&retry)==-ENOSPC && !retry);
        }
    }
    size_t used=0;
    f.portrait_row=-1;
    check(!dotr_deck_chrome_append(&hud,&f,1,false,rows,sizeof(rows),&used) && used);
    for(int x=-320;x<=640;x+=80) {
        used=0;
        f.scroll=x;
        /* At +400 the left edge of the title is still on screen; by +480
         * the entire bar, decorations included, is beyond the viewport. */
        check(!dotr_deck_title_append(&hud,&f,rows,sizeof(rows),&used) && (x>=480 ? !used : used));
    }
}

static _Alignas(32) uint8_t dialog[327680];
static unsigned long packet_hash(size_t size) {
    unsigned long sum=0;
    for(size_t i=0;i<size;i+=4) sum=sum*33+*(const uint32_t *)(dialog+i);
    return sum;
}
void check_deck_layers(unsigned mode,unsigned page,void (*check)(int)) {
    static dotr_picture_frame_t cache={.state=1,.session=15};
    static const uint32_t checksums[DOTR_PICTURE_COUNT];
    dotr_field_packet_buffer_t ui={dialog,sizeof(dialog),0};
    attempts=unpinned=0;
    check(!dotr_gallery_bank_capture(&bank,6,&media,7,48));
    const dotr_deck_frame_t *f=&bank.view.deck;
    check(f->mode==mode && (!f->scroll || f->detail_page==page));
    if(mode==9) check(f->selection==7 && !memcmp(f->password,"az09w3hj",8));
    if(mode==8) check(f->step==2 && f->rewards[2].extent==79 && f->rewards[0].extent==128);
    if(mode==0) check(f->library && f->digits[0]==76 && f->cells[99]==0);
    int rc;
    unsigned polls=0;
    do {
        rc=dotr_gallery_bank_prepare_art(&bank,checksums,&cache);
        ++polls;
    } while(rc==-EAGAIN && polls<6);
    check(!rc && attempts==cache.count*2 && polls==cache.count+1);
    if(mode==8) check(cache.count==4);
    if(cache.count) {
        ++cache.session;
        int stale=dotr_gallery_bank_lists(&bank,&ui);
        if(!stale) stale=dotr_gallery_bank_controls(&bank,0,&ui);
        check(stale==-ESTALE);
        --cache.session;
        ui.bytes=0;
    }
    check(!dotr_gallery_bank_lists(&bank,&ui) && ui.bytes);
    size_t lists=ui.bytes;
    check(!dotr_gallery_bank_controls(&bank,0,&ui) && (mode<7 || ui.bytes>lists));
    size_t size=ui.bytes;
    unsigned long hash=packet_hash(size);
    if(mode>=7) {
        ui.bytes=lists;
        ui.capacity=size-1;
        ui.bytes=0;
        check(dotr_gallery_bank_compose(&bank,&ui)==-ENOSPC && !ui.bytes);
    }
    ui.bytes=0;
    ui.capacity=size;
    check(!dotr_gallery_bank_compose(&bank,&ui) &&
          ui.bytes==size && packet_hash(size)==hash);
    check(!dotr_gallery_bank_retire(&bank) && !cache.count && unpinned==polls-1);
}

static void check_slot_packets(void (*check)(int)) {
    static dotr_slot_materials_t m;
    static dotr_slot_face_t face={.row=60,.refs=13};
    dotr_slot_bank_t b={.captured=true};
    dotr_field_packet_buffer_t ui={dialog,sizeof(dialog),32};
    check(!dotr_gallery_bank_capture(&bank,15,&media,7,48));
    b.frame.state=b.frame.flashing=1;
    b.frame.possible=b.frame.available=31;
    memset(b.frame.cells,16,sizeof(b.frame.cells));
    memset(b.frame.lines,16,sizeof(b.frame.lines));
    for(int i=0;i<13;++i) b.faces[i]=&face;
    for(int i=0;i<3;++i) {
        b.frame.reels[i].angle=i ? 176*i-1 : 0;
        b.frame.reels[i].spinning=1;
        b.frame.flares[i]=(dotr_slot_flare_t){.alpha=90,.divisions=9,.radius=32,.x=300,.y=200};
        for(int j=0;j<4;++j)
            b.frame.reels[i].cards[j]=(dotr_slot_card_t){60,48+j*88,88,0,118};
    }
    check(!dotr_slot_append(&bank,&m,&b,&ui) && ui.bytes>10000);
    b.frame.reward=60;
    for(int i=12;i<=13;++i) {
        b.frame.dialog=i;
        ui.bytes=32;
        check(!dotr_slot_append(&bank,&m,&b,&ui) && ui.bytes<65536);
        size_t n=ui.bytes;
        unsigned long hash=packet_hash(n);
        ui.capacity=n-1;
        ui.bytes=32;
        check(dotr_slot_append(&bank,&m,&b,&ui)==-ENOSPC && ui.bytes==32);
        ui.capacity=sizeof(dialog);
        check(!dotr_slot_append(&bank,&m,&b,&ui) && ui.bytes==n && packet_hash(n)==hash);
    }
    ui.bytes=32;
    b.frame.cells[0][0]=17;
    check(dotr_slot_append(&bank,&m,&b,&ui)==-ERANGE && ui.bytes==32);
    b.frame.cells[0][0]=0;
    b.faces[12]=NULL;
    check(dotr_slot_append(&bank,&m,&b,&ui)==-ESTALE && ui.bytes==32);
    check(!dotr_gallery_bank_retire(&bank));
}

static void check_bank(const pvr_txr_surface_t *font, void (*check)(int)) {
    static _Alignas(32) uint8_t span[245760];
    dotr_field_packet_buffer_t ui={span,sizeof(span),0};
    media.assets.medium=7;
    media.assets.phase=1; /* LOADING */
    media.with_banner_font=true;
    media.deck_font=true;
    media.digit_bank=32;
    media.button_bank=33;
    media.panel_materials.icons=icons;
    media.panel_materials.portrait_rows[1]=853;
    media.banner_font=*font;
    check(dotr_gallery_bank_capture(&bank,6,&media,7,31)==-EINVAL);
    check(dotr_gallery_bank_capture(&bank,6,&media,7,48)==-EAGAIN && !bank.owner);
    media.assets.phase=2; /* READY */
    media.banner_font.capacity--;
    check(dotr_gallery_bank_capture(&bank,6,&media,7,48)==-EBADMSG && !media.assets.frames[0]);
    media.banner_font.capacity++;
    check(!dotr_gallery_bank_capture(&bank,6,&media,7,48) && media.assets.frames[0]);
    check(dotr_gallery_bank_capture(&bank,6,&media,7,48)==-EBUSY);
    check_chrome(&bank.view.deck,check);
    media.panel_materials.portrait_rows[1]=-1;
    check(dotr_gallery_bank_lists(&bank,&ui)==-ENOENT && !ui.bytes);
    media.panel_materials.portrait_rows[1]=853;
    check(!dotr_gallery_bank_lists(&bank,&ui) && ui.bytes);
    size_t lists=ui.bytes;
    check(!dotr_gallery_bank_controls(&bank,0,&ui) && ui.bytes>lists);
    deck_bank_bytes=ui.bytes;
    ui.bytes=0;
    ui.capacity=lists-1;
    check(dotr_gallery_bank_lists(&bank,&ui)==-ENOSPC && !ui.bytes);
    ui.capacity=deck_bank_bytes-1;
    check(!dotr_gallery_bank_lists(&bank,&ui) && ui.bytes==lists);
    check(dotr_gallery_bank_controls(&bank,0,&ui)==-ENOSPC && ui.bytes==lists);
    ui.capacity++;
    check(!dotr_gallery_bank_controls(&bank,0,&ui) && ui.bytes==deck_bank_bytes);
    check(!dotr_gallery_bank_activate(&bank) && palette_writes==3);
    ++media.assets.frames[0];
    check(dotr_gallery_bank_activate(&bank)==-ESTALE);
    check(dotr_gallery_bank_retire(&bank)==-ESTALE && bank.owner==&media);
    --media.assets.frames[0];
    check(!dotr_gallery_bank_retire(&bank) && !bank.owner && !media.assets.frames[0]);
    check_gallery_ghosts(&media,check);
}

volatile unsigned map_peak;
volatile unsigned custom_peak,custom_error,custom_cases;
void check_custom_packets(void (*check)(int)) {
    size_t n=32;
    int rc=dotr_gallery_bank_capture(&bank,9,&media,7,48);
    check(!rc);
    if(rc) return;
    const dotr_custom_frame_t *f=&bank.view.custom;
    dotr_duel_panel_materials_t binding[6]={0};
    const dotr_duel_panel_materials_t *faces[6];
    for(int i=0;i<6;++i) {
        int row=f->players[i/3].portraits[i%3];
        binding[i].portrait_rows[0]=row&~1;
        binding[i].portrait_rows[1]=row|1;
        faces[i]=&binding[i];
    }
    memset(dialog,0x77,32);
    ++custom_cases;
    rc=dotr_custom_append(bank.media.materials,&bank.text,f,faces,dialog,sizeof(dialog),&n);
    if(rc && !custom_error) custom_error=custom_cases*1000-rc;
    check(!rc && n>32 && dialog[0]==0x77);
    if(!rc) {
        const pvr_vertex_t *v=(const pvr_vertex_t *)dialog;
        check(v[2].x==0 && v[3].x==320 && v[4].x==0 && v[5].x==320 &&
              v[2].argb==v[4].argb && v[3].argb==v[5].argb && v[2].argb!=v[3].argb);
        if(n-32>custom_peak) custom_peak=n-32;
        unsigned long hash=packet_hash(n);
        size_t retry=32;
        check(dotr_custom_append(bank.media.materials,&bank.text,f,faces,dialog,n-1,&retry)==-ENOSPC &&
              retry==32);
        check(!dotr_custom_append(bank.media.materials,&bank.text,f,faces,dialog,n,&retry) &&
              retry==n && packet_hash(n)==hash);
        dotr_custom_frame_t wrong=*f;
        wrong.players[0].leader=42;
        wrong.players[0].portraits[wrong.players[0].active_deck]=42;
        binding[wrong.players[0].active_deck].portrait_rows[0]=40;
        binding[wrong.players[0].active_deck].portrait_rows[1]=41;
        retry=32;
        check(dotr_custom_append(bank.media.materials,&bank.text,&wrong,faces,dialog,n,&retry)==-ENOENT &&
              retry==32);
    }
    check(!dotr_gallery_bank_retire(&bank) && !media.assets.frames[0]);
}
void check_map_packets(int mode,unsigned selection,void (*check)(int)) {
    dotr_field_packet_buffer_t ui={dialog,sizeof(dialog),32};
    memset(dialog,0x77,32);
    memset(&media.panel_materials.guide_buttons,0xa9,32);
    int rc=dotr_gallery_bank_capture(&bank,mode,&media,7,48);
    check(!rc && bank.owner==&media);
    if(rc) return;
    if(mode==9) {
        const dotr_custom_frame_t *f=&bank.view.custom;
        unsigned key=selection<24 ? 512+selection : selection<29 ? selection-24 :
                     selection<34 ? 256+selection-29 : selection-34;
        check(f->choices[2]==key && f->edit_map==(selection>=34));
    } else {
        check(bank.view.editor.selected==selection && bank.view.editor.icon_pulse==selection*12);
    }
    check(!dotr_gallery_bank_activate(&bank));
    rc=dotr_gallery_bank_map(&bank,&ui);
    check(!rc && ui.bytes>32 && dialog[0]==0x77);
    if(!rc) {
        if(map_peak<ui.bytes-32) map_peak=ui.bytes-32;
        size_t size=ui.bytes;
        unsigned long hash=packet_hash(size);
        const pvr_vertex_t *v=(const pvr_vertex_t *)dialog;
        unsigned cells=0,buttons=0;
        int match=1;
        for(size_t i=1;i<size/32;++i) {
            if(v[i].flags==0xa9a9a9a9) ++buttons;
            if(mode!=9 || cells==49 || v[i].flags!=PVR_CMD_VERTEX ||
               v[i].x!=378+16*(cells%7) || v[i].y!=300+16*(cells/7)) continue;
            unsigned kind=bank.view.custom.preview.field[cells++];
            unsigned u=kind<7 ? 141+16*kind : 128+16*(kind-7);
            if(v[i].u!=(u+0.5f)/256 || v[i].v!=((kind<7?240:144)+0.5f)/256 ||
               v[i+3].x!=v[i].x+16 || v[i+3].y!=v[i].y+16 ||
               v[i+3].flags!=PVR_CMD_VERTEX_EOL) match=0;
            /* Its right edge is also the next cell's left coordinate. */
            i+=3;
        }
        check(match && cells==(mode==9?49:0) && buttons);
        ui.bytes=32;
        ui.capacity=size-1;
        check(dotr_gallery_bank_map(&bank,&ui)==-ENOSPC && ui.bytes==32);
        ui.capacity=size;
        check(!dotr_gallery_bank_map(&bank,&ui) && ui.bytes==size && packet_hash(size)==hash);
    }
    check(!dotr_gallery_bank_retire(&bank) && !bank.owner && !media.assets.frames[0]);
}

void check_trade_details(void (*check)(int)) {
    static dotr_picture_frame_t cache={.state=1,.session=54};
    static const uint32_t checksums[DOTR_PICTURE_COUNT];
    dotr_field_packet_buffer_t ui={dialog,sizeof(dialog),0};
    attempts=unpinned=0;
    check(!dotr_gallery_bank_capture(&bank,8,&media,7,48));
    check(bank.view.panes[0].picture.row==863 && bank.view.panes[1].picture.row==864);
    check(dotr_gallery_bank_prepare_art(&bank,checksums,&cache)==-EAGAIN && !cache.count);
    check(dotr_gallery_bank_prepare_art(&bank,checksums,&cache)==-EAGAIN && cache.count==1);
    check(dotr_gallery_bank_compose(&bank,&ui)==-EAGAIN && !ui.bytes);
    check(!dotr_gallery_bank_prepare_art(&bank,checksums,&cache) && cache.count==2 && attempts==4);
    check(!dotr_gallery_bank_compose(&bank,&ui) && ui.bytes);
    size_t n=ui.bytes;
    unsigned long hash=packet_hash(n);
    ui.bytes=0;
    ++cache.session;
    check(dotr_gallery_bank_compose(&bank,&ui)==-ESTALE && !ui.bytes);
    --cache.session;
    check(!dotr_gallery_bank_compose(&bank,&ui) && ui.bytes==n && packet_hash(n)==hash);
    check(!dotr_gallery_bank_retire(&bank) && !cache.count && unpinned==2);
}

void check_trade_packets(const dotr_trade_prompts_t *f, void (*check)(int)) {
    dotr_field_packet_buffer_t ui={rows,sizeof(rows),0};
    unsigned before=palette_writes;
    check(!dotr_gallery_bank_capture(&bank,8,&media,7,48));
    check(bank.view.trade.lists[0].rows[4].card==37 &&
          bank.view.trade.lists[1].rows[4].card==71 &&
          bank.view.trade.lists[1].rows[4].offered==2);
    check(!dotr_gallery_bank_activate(&bank) && palette_writes==before+3);
    check(!dotr_gallery_bank_controls(&bank,0,&ui) && ui.bytes);
    size_t left=ui.bytes;
    check(!dotr_gallery_bank_controls(&bank,1,&ui) && ui.bytes>left);
    for(unsigned i=0;i<5;++i) {
        bank.view.trade.confirm=i==1;
        bank.view.trade.exit=i==2;
        bank.view.trade.notice=i==3;
        bank.view.trade.lists[1].ready=i==4;
        ui=(dotr_field_packet_buffer_t){dialog,sizeof(dialog),32};
        memset(dialog,0x77,32);
        check(!dotr_gallery_bank_compose(&bank,&ui) && ui.bytes>32 && dialog[0]==0x77);
        size_t n=ui.bytes;
        unsigned long hash=packet_hash(n);
        ui.capacity=n-1; ui.bytes=32;
        check(dotr_gallery_bank_compose(&bank,&ui)==-ENOSPC && ui.bytes==32);
        ui.capacity=n;
        check(!dotr_gallery_bank_compose(&bank,&ui) && ui.bytes==n && packet_hash(n)==hash);
    }
    check(!dotr_gallery_bank_retire(&bank) && !media.assets.frames[0]);
    dotr_duel_panel_materials_t hud={.icons=icons};
    memset(&hud.guide_buttons,0xab,32);
    const unsigned glyphs[][6]={{58,98,118,218,78,218},{98,58,118,218,78,218},
                                {218,138,158,242,98,118},{118,218,78,218}};
    for(unsigned port=0;port<2;++port) {
        for(unsigned variant=0;variant<3;++variant) {
            dotr_trade_prompts_t t=*f;
            t.ports[port].shortcuts=variant==1;
            if(variant==2) t.ports[port].group=2;
            size_t used=0;
            int status=dotr_trade_prompts_append(&hud,&t,port,rows,sizeof(rows),&used);
            check(!status && used>1312);
            unsigned count=0;
            int guide=0, match=1;
            for(size_t at=0;at<used;) {
                const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+at);
                if(v->flags!=PVR_CMD_VERTEX) {
                    guide=!memcmp(v,&hud.guide_buttons,32);
                    at+=32;
                    continue;
                }
                if(v->x<320*port || v[3].x>320*(port+1) || v[3].y>464)
                    match=0;
                if(guide) {
                    if(count>=6 || v->u*256!=glyphs[variant ? variant+1 : port][count])
                        match=0;
                    ++count;
                }
                at+=128;
            }
            check(match && count==(variant==2 ? 4 : 6));
            size_t retry=0;
            check(used && dotr_trade_prompts_append(&hud,&t,port,rows,used-1,&retry)==-ENOSPC && !retry);
        }
    }
    dotr_trade_prompts_t hidden={0};
    size_t used=0;
    check(!dotr_trade_prompts_append(&hud,&hidden,0,rows,sizeof(rows),&used) && !used);
    hidden.ports[0].cursor=true;
    hidden.ports[0].show_hints=true;
    check(!dotr_trade_prompts_append(&hud,&hidden,0,rows,sizeof(rows),&used) && used==1312);
}

static void check_cursor(const dotr_deck_frame_t *frame, void (*check)(int)) {
    dotr_duel_panel_materials_t hud={.icons=icons};
    dotr_deck_frame_t f=*frame;
    for(int side=0;side<2;++side) {
        f.mode=3+side;
        for(int row=0;row<5;++row) {
            f.columns[side].selected=row;
            size_t used=0;
            check(!dotr_deck_cursor_append(&hud,&f,rows,sizeof(rows),&used) && used==1312);
            const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+32);
            check(rows[0]==7 && v->x==6+320*side && v->y==126+54*row &&
                  v->v==224/256.f && v[31].x==314+320*side && v[31].y==184+54*row);
            check(v[32].x==1+320*side && v[39].x==319+320*side &&
                  v[32].u==50/256.f && v[34].u==0 && v[32].v==116/256.f &&
                  v[36].v==128/256.f && v[37].v==116/256.f);
        }
    }
    f.mode=3;
    f.columns[0].x=2;
    size_t used=0;
    check(!dotr_deck_cursor_append(&hud,&f,rows,sizeof(rows),&used));
    const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+32);
    check(v[32].x==0 && v[32].v==121/256.f);
    used=32;
    check(dotr_deck_cursor_append(&hud,&f,rows,1312,&used)==-ENOSPC && used==32);
}

static void check_lesson_prompts(void (*check)(int)) {
    static const dotr_practice_lesson_t owner={0};
    dotr_duel_panel_materials_t hud={0};
    memset(&hud.guide_buttons,0xab,32);
    unsigned total=0;
    for(unsigned id=0x9dc;id<=3072;++id) {
        if(id>0xbe8 && id<3054) continue;
        dotr_practice_after_t page={.dialog=DOTR_PRACTICE_TUTORIAL,.brightness=128,
                                    .message=id,.y=-144};
        dotr_field_packet_buffer_t b={rows,sizeof(rows),0};
        int ok=!dotr_practice_lesson_append(&owner,&page,&b,&hud);
        unsigned count=0, expected=0;
        switch(id) {
            case 2530: case 3012: expected=98; break;
            case 2533: case 2545: case 2547: case 2552: case 2555: case 2614:
            case 2844: case 3032: expected=58; break;
            case 2546: case 3020: expected=78; break;
            case 2880: case 2933: case 2950: case 2955: case 3018: expected=118; break;
            case 2560: expected=218; break;
            case 2608: case 2628: case 3019: case 3022: case 3035: case 3036:
            case 3042: case 3045: expected=138; break;
            case 2613: case 3015: expected=158; break;
        }
        for(size_t at=0;at+160<=b.bytes;at+=32) {
            if(memcmp(rows+at,&hud.guide_buttons,32)) continue;
            const pvr_vertex_t *v=(const pvr_vertex_t *)(rows+at+32);
            ok &= v->u*256==expected && v->v*128==100 && v->x>=0 && v[3].x<=640 &&
                  v->y>=16 && v[3].y<=464 && v[3].flags==PVR_CMD_VERTEX_EOL;
            ++count;
            if(id==2628) expected=count==1 ? 158 : 218;
            if(id==3019 || id==3042) expected=158;
            if(id==3032) expected=78;
            if(id==3035 || id==3036 || id==3045) expected=count==1 ? 158 : id==3045 ? 98 : 118;
        }
        unsigned keys = (id==2628 || id==3035 || id==3036 || id==3045) ? 3u :
                        (id==3019 || id==3032 || id==3042) ? 2u : !!expected;
        check(ok && count==keys);
        total+=count;
    }
    check(total==39);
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
    check_cursor(frame,check);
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
    check(v->x==36 && v->y==135 && v->u==208.f/256 && v->v==164.f/256 &&
          v[3].u==213.f/256 && v[3].v==176.f/256);
    check(rows[160]==7);
    v=(const pvr_vertex_t *)(rows+192);
    check(v[0].x==48 && v[0].y==131 && v[0].u==192.5f/256);
    check(v[4].x==64 && v[4].y==131 && v[8].x==48 && v[12].y==147);

    /* Card 2 has an eight-pixel glyph in a nine-pixel cell. */
    bytes=0;
    check(!dotr_deck_content_append(&icons,&text,&f.columns[0].cards[2],2,8,112,
                                    f.depth,rows,sizeof(rows),&bytes));
    v=(const pvr_vertex_t *)(rows+32);
    check(v->x==34 && v->u==213.f/256 && v[3].u==221.f/256);
    card->fresh=true;
    card->leader=true;
    card->color=6;
    bytes=0;
    check(!dotr_deck_content_append(&icons,&text,card,2,8,112,f.depth,rows,sizeof(rows),&bytes));
    v=(const pvr_vertex_t *)(rows+32);
    check(v->x==16 && v->u==96.5f/256 && v->v==32.5f/256);
    v=(const pvr_vertex_t *)(rows+736);
    check(v[8].x==108 && v[8].y==165 && v[8].u==33.f/256 && v[11].u==46.f/256);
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

static int check_tile(const dotr_deck_frame_t *frame, unsigned j, unsigned tile,
                      size_t expected) {
    dotr_deck_frame_t f={.depth=frame->depth,.deck=frame->deck,.ghost_count=1};
    f.ghosts[0].card=frame->columns[0].cards[j];
    f.ghosts[0].card.dim=false;
    dotr_field_packet_buffer_t b={rows,sizeof(rows),32};
    if(dotr_deck_ghost_row(&solids,&icons,&text,&f,0,tile,&b) ||
       b.bytes!=expected || rows[0]!=0x44) return 0;
    const pvr_vertex_t *v=(const pvr_vertex_t *)rows;
    for(unsigned i=1;i<b.bytes/32;++i)
        if((v[i].flags==PVR_CMD_VERTEX || v[i].flags==PVR_CMD_VERTEX_EOL) &&
           (v[i].x<0 || v[i].x>304 || v[i].y<54*tile || v[i].y>54*(tile+1)))
            return 0;
    return 1;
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
        check_bank(&font,check);
        check_slot_packets(check);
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
            if(id==671) check(check_tile(frame,j,id%8,b.bytes));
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
        check(check_tile(frame,j,id%8,b.bytes-tail));
    }
}
#endif
