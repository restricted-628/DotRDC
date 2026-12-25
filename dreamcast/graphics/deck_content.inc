/* Deck-specific composition with the same ordered writer as the HUD. */
#include "deck_content.h"

extern const uint8_t textAlphas[], textColors[], gSzDuel_aicolMsg[], sideColors[];
extern const uint8_t duelIcons[], duelAttrIcons[], windowFontGlyphs[], windowFontSizes[];
extern const char D_002BEFB7[];

static unsigned deck_channel(unsigned a, unsigned b) {
    unsigned product = a*b >> 7;
    return product > 255 ? 255 : product;
}

int dotr_deck_text_bind(dotr_deck_text_t *out, const pvr_txr_surface_t *font,
                        unsigned first_bank) {
    if(!out || !font || first_bank > 64-DOTR_DECK_INKS)
        return -EINVAL;
    if(!font->vram || font->layout != PVR_TXR_SURFACE_TWIDDLED ||
       font->format != PVR_TXR_SURFACE_PAL4BPP || font->mipmapped ||
       font->width != DUEL_FONT_WIDTH || font->height != DUEL_FONT_HEIGHT ||
       font->byte_size != DUEL_FONT_BYTES || font->capacity < DUEL_FONT_BYTES)
        return -EBADMSG;

    /* The HUD digit palette has already saturated the brighter gray values.
     * Apply each original message tint to the raw font-0 shades instead. */
    for(unsigned i=0; i<DOTR_DECK_INKS; ++i) {
        const uint8_t *ink = gSzDuel_aicolMsg + 4*i;
        for(unsigned j=0; j<16; ++j) {
            unsigned alpha = deck_channel(textAlphas[j], ink[3]);
            out->palettes[i][j] = ((alpha*255u+64u)>>7)<<24 |
                deck_channel(textColors[j],ink[2])<<16 |
                deck_channel(textColors[j],ink[1])<<8 |
                deck_channel(textColors[j],ink[0]);
        }
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY,
                         PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(first_bank+i),
                         DUEL_FONT_WIDTH,DUEL_FONT_HEIGHT,font->vram,PVR_FILTER_NONE);
        set_overlay_context(&c);
        c.txr.env = PVR_TXRENV_REPLACE;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&out->headers[i],&c);
    }
    out->first_bank = first_bank;
    out->bound = true;
    return 0;
}

typedef struct {
    panel_writer_t writer;
    const dotr_duel_icon_materials_t *windows;
    int x, y;
    int status;
} deck_writer_t;

typedef struct { uint16_t slot, u0, v0, u1, v1; } deck_cell_t;
_Static_assert(sizeof(deck_cell_t)==10, "resident duel window record");

static deck_cell_t deck_cell(const uint8_t *table, unsigned index) {
    deck_cell_t c;
    memcpy(&c,table+index*sizeof(c),sizeof(c));
    return c;
}

/* Only the name plate stretches slices. */
static void deck_tile(deck_writer_t *w, deck_cell_t c, float x, int y, int width, int height,
                      uint32_t color, unsigned bias) {
    if(w->status)
        return;
    if(c.slot<6 || c.slot>7 || c.u0>=c.u1 || c.v0>=c.v1 ||
       c.u1>256 || c.v1>256 || width<=0 || height<=0) {
        w->status = -EBADMSG;
        return;
    }
    const panel_quad_t q = {
        w->x+x, w->y+y, width, height,
        {c.u0*16+bias,c.v0*16+bias,c.u1*16+bias,c.v1*16+bias}, color,color,c.slot
    };
    w->status = emit_quad(&w->writer,q,&w->windows->images[c.slot-6],0x1p-12f,0x1p-12f);
}

/* HUD letters share cell edges. PVR already samples at pixel centers:
 * keep the origin integral and don't add the GS half-texel bias again. */
static void deck_glyph(deck_writer_t *w, deck_cell_t c, int x, int y, int advance,
                       uint32_t color) {
    const int width = c.u1-c.u0;
    deck_tile(w,c,x+(advance-width)/2,y,width,c.v1-c.v0,color,0);
}

static void deck_icon(deck_writer_t *w, const uint8_t *table, unsigned index, int x, int y) {
    const deck_cell_t c = deck_cell(table,index);
    deck_tile(w,c,x,y,c.u1-c.u0,c.v1-c.v0,0xffffffffu,8);
}

static void deck_number(deck_writer_t *w, int x, int y, unsigned columns, unsigned value) {
    const int advance = windowFontSizes[2];
    /* Generate in reading order. Space padding moves the origin only. */
    uint8_t reverse[4];
    unsigned digits = 0;
    do {
        if(digits==columns || digits==sizeof(reverse)) {
            w->status = -ERANGE;
            return;
        }
        reverse[digits++] = value%10;
        value /= 10;
    } while(value);
    x += (int)(columns-digits)*advance;
    while(digits) {
        const deck_cell_t c = deck_cell(windowFontGlyphs,37+26+reverse[--digits]);
        deck_glyph(w,c,x,y,advance,0xffffffffu);
        x += advance;
    }
}

static void deck_leader(deck_writer_t *w, unsigned deck) {
    /* Font 0, centered, proportional. The fixed caption is "DECK LEADER". */
    int width = 0;
    for(unsigned i=0; i<11; ++i) {
        int ch = D_002BEFB7[i];
        if(ch==' ') {
            width += windowFontSizes[0]/2;
            continue;
        }
        if(ch<'A' || ch>'Z') {
            w->status = -EBADMSG;
            return;
        }
        deck_cell_t c = deck_cell(windowFontGlyphs,ch-'A');
        width += c.u1-c.u0;
    }
    int left = 160-width/2;
    for(unsigned i=0; i<11; ++i) {
        int ch = D_002BEFB7[i];
        if(ch==' ') {
            left += windowFontSizes[0]/2;
            continue;
        }
        deck_cell_t c = deck_cell(windowFontGlyphs,ch-'A');
        deck_glyph(w,c,left,37,c.u1-c.u0,0xffffffffu);
        left += c.u1-c.u0;
    }
    deck_icon(w,duelIcons,227+deck,263,16);
}

static void deck_plate(deck_writer_t *w, unsigned color) {
    const uint8_t *ink = sideColors+8*color+4;
    uint32_t tint = 0xff000000u;
    for(unsigned i=0; i<3; ++i) {
        unsigned level = (ink[i]*255u+64u)>>7;
        tint |= (level>255 ? 255 : level) << (8*i);
    }
    /* Style 0 ExBoard uses the same eight cells as a style 9 frame. */
    const deck_cell_t first=deck_cell(duelIcons,140), last=deck_cell(duelIcons,148);
    const int left=first.u1-first.u0, right=last.u1-last.u0;
    const int top=first.v1-first.v0, bottom=last.v1-last.v0;
    const int xs[] = {72,72+left,248-right,248};
    const int ys[] = {3,3+top,35-bottom,35};
    for(unsigned j=0; j<3; ++j)
        for(unsigned i=0; i<3; ++i)
            if(i!=1 || j!=1)
                deck_tile(w,deck_cell(duelIcons,140+3*j+i),xs[i],ys[j],
                          xs[i+1]-xs[i],ys[j+1]-ys[j],tint,0);
}

int dotr_deck_content_append(const dotr_duel_icon_materials_t *windows,
                             const dotr_deck_text_t *text, const dotr_deck_card_t *card,
                             unsigned deck, int x, int y, uint32_t depth,
                             void *packets, size_t capacity, size_t *written) {
    if(!windows || !card || !packets || !written || *written>capacity ||
       (((uintptr_t)packets | *written)&31u) || deck>2 || depth>0xffffffu)
        return -EINVAL;
    if(card->empty || x<=-304 || x>=640 || y<=-54 || y>=448)
        return 0;
    if(!text || !text->bound)
        return -ENOENT;
    if(card->card>=DUEL_FONT_CARD_COUNT || card->message!=DUEL_FONT_CARD_BASE+card->card ||
       card->color<6 || card->color>11 || card->rank>12 ||
       card->kind_icon>25 || card->attr_icon>=9 || card->total>9)
        return -EBADMSG;

    deck_writer_t w = {
        .writer={.packets=packets,.capacity=capacity,.used=*written,.depth=(depth+1u)*0x1p-24f},
        .windows=windows,.x=x,.y=y,
    };
    if(card->fresh)
        deck_icon(&w,duelIcons,245,8,7);
    else
        deck_number(&w,8,7,3,card->card);
    if(card->monster && card->rank>0) {
        unsigned rank=card->rank-1, marks=rank%3+1;
        deck_icon(&w,duelIcons,198+rank/3,40,3);
        if(marks&1)
            deck_icon(&w,duelIcons,202,56,3);
        if(marks&2) {
            deck_icon(&w,duelIcons,202,40,3);
            deck_icon(&w,duelIcons,202,56,19);
        }
    }
    deck_icon(&w,duelIcons,card->kind_icon,4,26);
    deck_icon(&w,duelAttrIcons,card->attr_icon,30,26);
    if(card->leader) {
        deck_leader(&w,deck);
    } else {
        if(card->monster) {
            deck_icon(&w,duelIcons,215,56,35);
            deck_number(&w,78,37,2,card->level);
            deck_icon(&w,duelIcons,211,248,3);
            deck_number(&w,264,5,4,card->attack);
            deck_icon(&w,duelIcons,212,248,19);
            deck_number(&w,264,21,4,card->defense);
        }
        deck_icon(&w,duelIcons,216,104,35);
        deck_number(&w,126,37,3,card->cost);
        deck_icon(&w,duelIcons,card->total<9 ? 203 : 204,173,35);
        deck_number(&w,192,37,1,card->copies[3]);
        for(int i=0; i<3; ++i) {
            deck_icon(&w,duelIcons,230+i,205+i*32,35);
            deck_number(&w,224+i*32,37,1,card->copies[i]);
        }
    }
    if(w.status)
        return w.status;
    deck_plate(&w,card->color);
    if(w.status)
        return w.status;
    for(int i=0; i<DOTR_DECK_INKS; ++i) {
        int rc = emit_font_line(&w.writer,&text->headers[i],card->message,x+78-i,y+9-i,168);
        if(rc)
            return rc;
    }
    *written = w.writer.used;
    return 0;
}
