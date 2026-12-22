/* Share the window cells, clipped strip writer and Maple guide with the HUD.
 * Message references are word ranges, not character counts. Resolve them at
 * capture so a live name change cannot alter a replay. */
#include "campaign_map_text.h"

extern const int32_t D_002D19D0[];
extern const uint16_t StringBlob[];
enum { MAP_MESSAGES = 3073, MAP_WORDS = 74252 };

static int map_trace(dotr_map_layout_t *p, unsigned at, unsigned depth, unsigned *budget) {
    if(at >= MAP_WORDS || depth >= 8 || !*budget) return -EBADMSG;
    --*budget;
    const unsigned word = StringBlob[at], code = word & 8191;
    if(word & 0x4000) {
        if(at+1 >= MAP_WORDS) return -EBADMSG;
        const unsigned id = StringBlob[at+1] & 0x3fff;
        if(id >= MAP_MESSAGES || (unsigned)D_002D19D0[id] >= MAP_WORDS) return -EBADMSG;
        unsigned pos = D_002D19D0[id] + (code >> 6), left = code & 63;
        while(left) {
            int n = map_trace(p,pos,depth+1,budget);
            if(n < 0 || (unsigned)n > left) return -EBADMSG;
            pos += n;
            if(StringBlob[pos-1] & 0x8000) break;
            left -= n;
        }
        return 2;
    }
    if(p->count >= COUNT(p->words) || code >= 369) return -EBADMSG;
    if(code == (StringBlob[0] & 8191)) {
        if(++p->line >= 17) return -EBADMSG;
        p->pen = p->columns = 0;
        p->words[p->count++] = 0xffff;
    } else {
        if(++p->columns > 53) return -EBADMSG;
        p->words[p->count++] = word & 0x3fff;
        p->pen += word & 0x2000 ? 12 : 22;
        if(p->pen > p->width) p->width = p->pen;
    }
    return 1;
}

int dotr_map_measure(dotr_map_layout_t *p, int id) {
    if(!p) return -EINVAL;
    p->measured = -1;
    if((unsigned)id >= MAP_MESSAGES) return -ERANGE;
    p->count = p->width = p->pen = p->line = p->columns = 0;
    unsigned at = D_002D19D0[id], budget = 2048;
    do {
        int n = map_trace(p,at,0,&budget);
        if(n < 0) return n;
        at += n;
    } while(!(StringBlob[at-1] & 0x8000));
    if(!p->width) return -ENODATA;
    p->measured = id;
    return p->width;
}

static int map_message(panel_writer_t *w, dotr_map_layout_t *p,
                       const dotr_map_font_t *font, const dotr_map_text_t *item) {
    if(!p->count || p->measured != item->value || item->value < 0) {
        int rc = dotr_map_measure(p,item->value);
        if(rc < 0) return rc;
    }
    p->measured = -1;
    const uint8_t *c = item->color;
    if(c[0]!=c[1] || c[1]!=c[2] || c[3]!=128 ||
       (c[0]!=64 && c[0]!=128 && c[0]!=255)) return -ENOTSUP;
    if(!(item->scale_x>0 && item->scale_x<=1) || item->scale_y!=1) return -ERANGE;
    const pvr_poly_hdr_t *header = font->ink + (c[0]==64 ? 0 : c[0]==128 ? 1 : 2);
    const unsigned width = (unsigned)(p->width * item->scale_x);
    if(!width) return 0;
    const float scale = (float)width / p->width;
    unsigned pen=0, line=0;
    for(unsigned i=0; i<p->count; ++i) {
        unsigned word=p->words[i];
        if(word==0xffff) { pen=0; ++line; continue; }
        unsigned id=word&8191, advance=word&0x2000 ? 12 : 22;
        unsigned u=id%21*24*16, v=id/21*24*16;
        const panel_quad_t q = {item->x+(int)pen*scale, item->y+22*(int)line, (int)advance*scale, 22,
            {u,v,u+advance*16,v+22*16},0xffffffffu,0xffffffffu,0};
        int rc=emit_quad(w,q,header,0x1p-13f,0x1p-13f);
        if(rc) return rc;
        pen+=advance;
    }
    return 0;
}

int dotr_map_text_append(dotr_map_layout_t *layout, const dotr_map_font_t *font,
    const dotr_duel_panel_materials_t *panels, const dotr_map_text_t *t,
    dotr_field_packet_buffer_t *s) {
    if(!layout || !font || !panels || !t || !s || !s->packets || s->bytes>s->capacity ||
       (((uintptr_t)s->packets|s->bytes)&31)) return -EINVAL;
    deck_writer_t w = {.writer={panels,NULL,s->packets,s->capacity,s->bytes,0,1.f},
                       .windows=&panels->icons};
    if(t->kind==DOTR_MAP_MESSAGE) {
        w.status=map_message(&w.writer,layout,font,t);
    } else {
        if((unsigned)t->font>2 || (unsigned)t->count>sizeof t->label ||
           (t->flags & ~35) || (t->kind!=DOTR_MAP_LABEL && t->kind!=DOTR_MAP_DIGITS))
            return -EINVAL;
        const int step=windowFontSizes[t->font*2];
        int width=0, value=t->value;
        if(t->kind==DOTR_MAP_DIGITS && value<0) return -ERANGE;
        deck_cell_t cells[6]={0};
        int advances[6];
        for(int i=t->count-1; i>=0; --i) {
            int ch=t->label[i];
            if(t->kind==DOTR_MAP_DIGITS) {
                ch=value || i==t->count-1 || (t->flags&32) ? '0'+value%10 : ' ';
                value/=10;
            }
            int glyph = ch>='0' && ch<='9' ? ch-'0'+26 :
                        ch>='A' && ch<='Z' ? ch-'A' :
                        ch>='a' && ch<='z' ? ch-'a' : ch=='?' ? 36 : -1;
            if(glyph>=0) cells[i]=deck_cell(windowFontGlyphs,t->font*37+glyph);
            advances[i]=!(t->flags&1) ? step : glyph<0 ? step/2 : cells[i].u1-cells[i].u0;
            width+=advances[i];
        }
        int x=t->x-((t->flags&2) ? width/2 : 0);
        for(int i=0; i<t->count; ++i) {
            const deck_cell_t c=cells[i];
            int size=c.u1-c.u0;
            if(size) deck_tile(&w,c,x+0.5f*(advances[i]-size),t->y,size,c.v1-c.v0,0xffffffff,8);
            x+=advances[i];
        }
    }
    if(!w.status) s->bytes=w.writer.used;
    return w.status;
}
