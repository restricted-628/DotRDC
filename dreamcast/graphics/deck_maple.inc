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
