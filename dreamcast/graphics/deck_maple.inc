#include "dreamcast/maple_controls.h"

/* DUELGUID already owns the first port's Maple glyphs. Read named cells,
 * never the legacy button sprites in the window texture. */
static const guide_tile_t *maple_button(unsigned key) {
    switch(key) {
        case DOTR_KEY_A: return &maple_A;
        case DOTR_KEY_B: return &maple_B;
        case DOTR_KEY_X: return &maple_X;
        case DOTR_KEY_Y: return &maple_Y;
        case DOTR_KEY_L: return &maple_L;
        case DOTR_KEY_R: return &maple_R;
        case DOTR_KEY_START: return &maple_START;
        case DOTR_KEY_UP: case DOTR_KEY_DOWN: return &maple_up_down;
        default: return NULL;
    }
}

int dotr_maple_glyph_append(const dotr_duel_panel_materials_t *materials, unsigned key,
                            int x, int y, void *packets, size_t capacity, size_t *written) {
    const guide_tile_t *tile = maple_button(key);
    if(!tile || !materials || !packets || !written || *written>capacity ||
       (((uintptr_t)packets|*written)&31u))
        return -EINVAL;
    panel_writer_t w = {materials,NULL,packets,capacity,*written,0,0xffffff * 0x1p-24f};
    int status = emit_guide_tile(&w,*tile,x,y,&materials->guide_buttons);
    if(!status)
        *written = w.used;
    return status;
}

static void hint_button(deck_writer_t *w, unsigned key) {
    if(w->status) return;
    const guide_tile_t *tile = maple_button(key);
    if(!tile) {
        w->status = -EINVAL;
        return;
    }
    w->status = emit_guide_tile(&w->writer,*tile,w->x,w->y,&w->writer.materials->guide_buttons);
    w->x += 23;
}

static void hint_label(deck_writer_t *w, const char *label) {
    for(; *label && !w->status; ++label) {
        unsigned glyph = *label=='2' ? 28 : (unsigned)(*label-'A');
        if(glyph>=37) {
            w->status = -EINVAL;
            return;
        }
        const deck_cell_t c = deck_cell(windowFontGlyphs,37+glyph);
        deck_tile(w,c,0,5,c.u1-c.u0,c.v1-c.v0,0xffffffffu,8);
        w->x += c.u1-c.u0+1;
    }
    w->x += 12;
}

/* Frame style 6 and decoration 4 are shared by both deck lists and both
 * trade ports. Keep the arrows rotated/mirrored even on clipped slides. */
static void deck_wings(deck_writer_t *w,int x,int y,int span,unsigned kind) {
    extern const uint8_t windowDecoOffsets[];
    const deck_cell_t c=deck_cell(duelIcons,47+kind);
    const int width=c.v1-c.v0, height=c.u1-c.u0, shift=windowDecoOffsets[kind];
    for(unsigned right=0; !w->status && right<2; ++right) {
        const int dx=x+(right ? span+shift-width-1 : 1-shift);
        size_t before=w->writer.used;
        deck_tile(w,c,dx,y+1,width,height,0xffffffffu,0);
        if(w->status || before==w->writer.used) continue;
        pvr_vertex_t *v=(pvr_vertex_t *)(w->writer.packets+w->writer.used-4*sizeof(*v));
        for(unsigned k=0; k<4; ++k) {
            float offset=v[k].x-(w->x+dx);
            v[k].u=(k&2 ? c.u0 : c.u1)*0x1p-8f;
            v[k].v=(right ? c.v1-offset : c.v0+offset)*0x1p-8f;
        }
    }
}

static void list_cursor(deck_writer_t *w) {
    extern const uint8_t windowFrameOffsets[];
    const uint8_t *margin = windowFrameOffsets+6*4;
    const unsigned base = 59+6*9;
    const deck_cell_t tl=deck_cell(duelIcons,base), br=deck_cell(duelIcons,base+8);
    const int x[] = {-margin[0], tl.u1-tl.u0-margin[0],
                     304+margin[1]-(br.u1-br.u0), 304+margin[1]};
    const int y[] = {-margin[2], tl.v1-tl.v0-margin[2],
                     54+margin[3]-(br.v1-br.v0), 54+margin[3]};
    for(unsigned j=0; j<3; ++j)
        for(unsigned i=0; i<3; ++i)
            if(i!=1 || j!=1)
                deck_tile(w,deck_cell(duelIcons,base+3*j+i),x[i],y[j],
                          x[i+1]-x[i],y[j+1]-y[j],0xffffffffu,0);
    deck_wings(w,0,0,304,4);
}

int dotr_deck_cursor_append(const dotr_duel_panel_materials_t *materials,
                            const dotr_deck_frame_t *frame, void *packets,
                            size_t capacity, size_t *written) {
    if(!frame || !materials || !packets || !written || *written>capacity ||
       (((uintptr_t)packets|*written)&31u) || frame->depth>0xffffffu)
        return -EINVAL;
    const dotr_pad_context_t context=dotr_gallery_context(6,0,frame->mode);
    if(context!=DOTR_PAD_DECK && context!=DOTR_PAD_TRUNK)
        return 0;
    const dotr_deck_column_t *col=&frame->columns[context==DOTR_PAD_DECK];
    if(!col->visible) return 0;
    if(col->selected>=DOTR_DECK_ROWS) return -EINVAL;
    deck_writer_t w={
        .writer={materials,NULL,packets,capacity,*written,0,(frame->depth+1u)*0x1p-24f},
        .windows=&materials->icons, .x=col->x, .y=112+54*col->selected,
    };
    list_cursor(&w);
    if(!w.status) *written=w.writer.used;
    return w.status;
}

int dotr_trade_prompts_append(const dotr_duel_panel_materials_t *materials,
                              const dotr_trade_prompts_t *frame, unsigned port,
                              void *packets, size_t capacity, size_t *written) {
    if(!frame || !materials || !packets || !written || *written>capacity || port>1 ||
       (((uintptr_t)packets|*written)&31u) || frame->depth>0xffffffu)
        return -EINVAL;
    const dotr_trade_controls_t *p=&frame->ports[port];
    if(!p->list && !p->cursor) return 0;
    if(p->row>=DOTR_DECK_ROWS || p->group>2) return -EINVAL;
    const int x=8+320*port, y=112+54*p->row;
    deck_writer_t w={
        .writer={materials,NULL,packets,capacity,*written,0,(frame->depth+1u)*0x1p-24f},
        .windows=&materials->icons, .x=x, .y=y,
    };
    if(p->cursor) list_cursor(&w);
    if(!w.status && p->list && (p->shortcuts || p->show_hints)) {
        /* Each player has an independent idle timer. Keep both lines
         * inside this half, including on the fifth selectable row. */
        const panel_quad_t strip={x,y+54,304,48,{0},0xff14253cu,0xff14253cu,0};
        w.status=emit_quad(&w.writer,strip,&materials->solid,0,0);
        w.x=x+4;
        w.y=y+55;
        if(p->shortcuts) {
            hint_label(&w,"HOLD");
            hint_button(&w,DOTR_KEY_START);
            w.x+=12;
            hint_button(&w,dotr_gallery_chords[DOTR_SORT_PREV].key);
            hint_button(&w,dotr_gallery_chords[DOTR_SORT_NEXT].key);
            hint_label(&w,"SORT");
            hint_button(&w,dotr_gallery_chords[DOTR_SECOND_PREV].key);
            hint_label(&w,"SORT2");
        } else if(p->has_card) {
            /* Player two's offer and withdraw buttons are reversed. */
            if(p->group!=2) {
                hint_button(&w,port ? DOTR_KEY_X : DOTR_KEY_A);
                hint_label(&w,"ADD");
                hint_button(&w,port ? DOTR_KEY_A : DOTR_KEY_X);
                hint_label(&w,"REMOVE");
            }
            hint_button(&w,DOTR_KEY_Y);
            hint_label(&w,"DETAIL");
        }
        if(w.x-12>x+304) return -EOVERFLOW;
        w.x=x+4;
        w.y+=23;
        if(p->shortcuts) {
            hint_button(&w,dotr_gallery_chords[DOTR_EXTRA_LEFT].key);
            hint_label(&w,"PREV");
            hint_button(&w,dotr_gallery_chords[DOTR_EXTRA_RIGHT].key);
            hint_label(&w,"NEXT");
            hint_label(&w,"GROUP");
        } else {
            hint_button(&w,DOTR_KEY_START);
            hint_label(&w,"READY");
            if(frame->ports[port^1].list) {
                hint_button(&w,DOTR_KEY_B);
                hint_label(&w,"BACK");
            }
            hint_label(&w,"HOLD");
            hint_button(&w,DOTR_KEY_START);
            hint_label(&w,"MORE");
        }
        if(w.x-12>x+304) return -EOVERFLOW;
    }
    if(!w.status) *written=w.writer.used;
    return w.status;
}

int dotr_deck_hints_append(const dotr_duel_panel_materials_t *materials,
                           const dotr_deck_frame_t *frame, void *packets,
                           size_t capacity, size_t *written) {
    if(!frame || !materials || !packets || !written || *written>capacity ||
       (((uintptr_t)packets|*written)&31u) || frame->depth>0xffffffu)
        return -EINVAL;
    const dotr_pad_context_t context = dotr_gallery_context(6,0,frame->mode);
    if(context==DOTR_PAD_PLAIN || !(frame->shortcuts || frame->show_hints))
        return 0;

    const dotr_deck_column_t *col = &frame->columns[context==DOTR_PAD_DECK];
    if(context!=DOTR_PAD_LIBRARY && !col->visible)
        return 0;
    if(context!=DOTR_PAD_LIBRARY && col->selected>=DOTR_DECK_ROWS)
        return -EINVAL;
    const int y = context==DOTR_PAD_LIBRARY ? 386 : 166+54*col->selected;
    deck_writer_t w = {
        .writer = {materials,NULL,packets,capacity,*written,0,(frame->depth+1u)*0x1p-24f},
        .windows = &materials->icons, .x=14, .y=y,
    };
    const panel_quad_t strip = {8,y-1,624,24,{0},0xff14253cu,0xff14253cu,0};
    w.status = emit_quad(&w.writer,strip,&materials->solid,0,0);
    if(frame->shortcuts) {
        hint_label(&w,"HOLD");
        hint_button(&w,DOTR_KEY_START);
        w.x += 12;
        hint_button(&w,dotr_gallery_chords[DOTR_SORT_PREV].key);
        hint_button(&w,dotr_gallery_chords[DOTR_SORT_NEXT].key);
        hint_label(&w,context==DOTR_PAD_LIBRARY ? "PAGE" : "SORT");
        unsigned n = dotr_gallery_chord_count(context);
        if(n>DOTR_SECOND_NEXT) {
            hint_button(&w,dotr_gallery_chords[DOTR_SECOND_PREV].key);
            hint_label(&w,"SORT2");
        }
        if(n>DOTR_EXTRA_RIGHT) {
            hint_button(&w,dotr_gallery_chords[DOTR_EXTRA_LEFT].key);
            hint_label(&w,"REINCARNATE");
            hint_button(&w,dotr_gallery_chords[DOTR_EXTRA_RIGHT].key);
            hint_label(&w,"PASSWORD");
        }
    } else {
        if(context==DOTR_PAD_LIBRARY) {
            hint_button(&w,DOTR_KEY_A);
            hint_label(&w,"VIEW");
        } else {
            if(!col->cards[col->selected].leader) {
                hint_button(&w,DOTR_KEY_A);
                hint_label(&w,"ADD");
            }
            hint_button(&w,DOTR_KEY_X);
            hint_label(&w,"REMOVE");
            hint_button(&w,DOTR_KEY_Y);
            hint_label(&w,frame->mode==2 || frame->mode==5 ? "VIEW" : "DETAIL");
            hint_button(&w,DOTR_KEY_START);
            hint_label(&w,context==DOTR_PAD_TRUNK ? "LEADER" : "DECK");
        }
        hint_button(&w,DOTR_KEY_B);
        hint_label(&w,"BACK");
        hint_label(&w,"HOLD");
        hint_button(&w,DOTR_KEY_START);
        hint_label(&w,"MORE");
    }
    if(w.status)
        return w.status;
    if(w.x-12>632)
        return -EOVERFLOW;
    *written = w.writer.used;
    return 0;
}
