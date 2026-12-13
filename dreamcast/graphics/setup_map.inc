/* Custom Duel's two selectors share the same layout. Map Edit keeps the
 * graph and the field/command guides, but the actual board is a world draw. */
extern const char D_002BF06E[], D_002BF074[];

static void setup_panel(deck_writer_t *w,int x,int y,int width,int height,unsigned side,unsigned style) {
    const uint8_t *p=sideColors+side*8;
    uint32_t a=0xff000000u|(p[2]<<16)|(p[1]<<8)|p[0];
    uint32_t b=0xff000000u|(p[6]<<16)|(p[5]<<8)|p[4];
    for(int i=0;i<2 && !w->status;++i) {
        panel_quad_t q={x,y+i*height/2,width,height/2,{0},i?b:a,i?a:b,0};
        w->status=emit_quad(&w->writer,q,&w->writer.materials->solid,0,0);
    }
    deck_border(w,x,y,width,height,style,0xffffffffu);
}

static void setup_choices(deck_writer_t *w,const dotr_deck_text_t *text,
                          const dotr_custom_frame_t *f) {
    const int title_width=f->edit_map?208:178;
    const int left=320-title_width/2;
    const unsigned shadow=sideColors[12*8]*sideColors[12*8+3]>>7;
    deck_flash(w,left,224,title_width,32,shadow,true);
    deck_border(w,left,224,title_width,32,4,0xffffffffu);
    deck_wings(w,left,224,title_width,3);
    deck_message(w,text,f->edit_map?136:137,320,229,title_width,true);
    setup_panel(w,30,256,580,170,0,11);

    deck_flash(w,125,279,236,124,shadow,true);
    panel_quad_t selected={123,329,240,24,{0},0xff800000u,0xff800000u,0};
    if(!w->status) w->status=emit_quad(&w->writer,selected,&w->writer.materials->solid,0,0);
    deck_border(w,123,277,240,128,6,0xffffffffu);

    pvr_poly_hdr_t digits=w->writer.materials->digits;
    digits.m2.shading=PVR_TXRENV_MODULATEALPHA;
    for(unsigned i=0;i<5 && !w->status;++i) {
        unsigned owner=f->choices[i]>>8, number=f->choices[i]&255;
        if(owner>2 || number>=(owner==2?24u:5u) || (f->edit_map && owner)) {
            w->status=-ERANGE;
            return;
        }
        const int y=282+i*24;
        static const unsigned label[]={139,140,138};
        deck_message_ink(w,text,label[owner],135,y,176,false,i==2?2:1);
        if(!w->status)
            w->status=emit_number(&w->writer,311,y,2,number,true,
                                  i==2?0xffffffffu:0xff666666u,&digits);
    }
    w->writer.last=NULL;
    /* Page keys are active only on the combined list. */
    if(f->choose_map) {
        deck_key(w,DOTR_KEY_L,157,261);
        deck_key(w,DOTR_KEY_R,157,405);
    }
    deck_key(w,DOTR_KEY_UP,125,332);
    deck_key(w,DOTR_KEY_UP,353,332);
    deck_border(w,36,262,78,158,9,0xff5f0000u);
    deck_key(w,DOTR_KEY_X,44,302);
    deck_key(w,DOTR_KEY_A,44,321);
    deck_caption(w,f->edit_map?D_002BF074:D_002BF06E,67,312,1,false,0xffffffffu);
    deck_key(w,DOTR_KEY_B,44,375);
    deck_caption(w,D_002BEF93,67,377,1,false,0xffffffffu);
}

static void setup_preview(deck_writer_t *w,const dotr_terrain_grid_t *grid) {
    /* A single header covers all 49 icons on the same resident texture. */
    for(unsigned i=0;i<49 && !w->status;++i) {
        if(grid->field[i]>=10) { w->status=-ERANGE; return; }
        deck_icon(w,duelIcons,270+grid->field[i],378+16*(i%7),284+16*(i/7));
    }
    deck_border(w,371,277,126,126,1,0xffffffffu);
    deck_icon(w,duelIcons,48,402,266);
    const panel_quad_t bottom={402,391,64,23,{8,23*16-8,64*16+8,0},
                               0xffffffffu,0xffffffffu,7};
    if(!w->status) w->status=emit_quad(&w->writer,bottom,&w->windows->images[1],
                                        0x1p-12f,0x1p-12f);
}

static void setup_graph(deck_writer_t *w,const dotr_terrain_grid_t *grid,
                        const dotr_editor_frame_t *editor) {
    const int x=editor?27:521, y=editor?149:261;
    if(editor) setup_panel(w,6,144,110,170,0,11);
    /* Backgrounds don't overlap. Batch like materials before drawing all
     * borders and counts, avoiding ten invert/add/invert changes. */
    for(int i=0;i<10;++i) deck_icon(w,duelIcons,270+i,x-16,y+i*16);
    if(editor) deck_flash(w,x-16,y+editor->selected*16,16,16,editor->icon_pulse,false);
    deck_flash(w,x,y,84,160,sideColors[13*8]*sideColors[13*8+3]>>7,true);
    if(w->status) return;
    w->status=dotr_terrain_bars_append(&w->writer.materials->solid,grid,x,y,0xfffff8,
                                       w->writer.packets,w->writer.capacity,&w->writer.used);
    w->writer.last=NULL;
    for(int i=0;i<10;++i)
        deck_border(w,x,y+i*16,84,16,5,0xffffffffu);
    /* Font 0, two centered fixed-width cells, leading space rather than zero. */
    const int step=windowFontSizes[0];
    for(int i=0;i<10 && !w->status;++i) {
        unsigned count=grid->count[i];
        if(count>49) { w->status=-ERANGE; return; }
        for(int j=count<10?1:0;j<2;++j) {
            deck_cell_t c=deck_cell(windowFontGlyphs,26+(j?count%10:count/10));
            int width=c.u1-c.u0;
            deck_tile(w,c,x+42+(j-1)*step+(step-width)*0.5f,y+2+16*i,
                      width,c.v1-c.v0,0xffffffffu,8);
        }
    }
}

static void setup_editor_guides(deck_writer_t *w,const dotr_deck_text_t *text,unsigned field) {
    if(w->status) return;
    /* In the editor the guide is on the right but still belongs to player 1.
     * Both triggers cycle terrain. A and X accept, B cancels. */
    w->status=emit_guide_frame(&w->writer,field_frame,COUNT(field_frame),6,336);
    deck_message(w,text,71+field,54,403,84,true);
    if(!w->status) w->status=emit_guide_frame(&w->writer,guide_left,COUNT(guide_left),538,336);
    deck_key(w,DOTR_KEY_L,542,340);
    deck_key(w,DOTR_KEY_R,560,340);
    deck_key(w,DOTR_KEY_A,552,362);
    deck_key(w,DOTR_KEY_X,552,384);
    deck_key(w,DOTR_KEY_B,552,406);
    for(int i=0;i<4 && !w->status;++i)
        w->status=emit_guide_tile(&w->writer,guide_rows[20][i].label,582,340+i*22,
                                   &w->writer.materials->guide_text);
}

int dotr_setup_map_append(const dotr_duel_panel_materials_t *m,const dotr_deck_text_t *text,
                          const dotr_custom_frame_t *custom,const dotr_editor_frame_t *editor,
                          void *packets,size_t capacity,size_t *used) {
    if(!m || !text || !text->bound || !packets || !used || *used>capacity ||
       (((uintptr_t)packets|*used)&31u) || !!custom==!!editor) return -EINVAL;
    deck_writer_t w={.writer={m,NULL,packets,capacity,*used,0,0xfffff9u*0x1p-24f},
                     .windows=&m->icons};
    if(custom) {
        if(custom->choose_map==custom->edit_map) return -EINVAL;
        setup_choices(&w,text,custom);
        setup_preview(&w,&custom->preview);
    } else {
        if(editor->selected>=10 || editor->icon_pulse>128) return -ERANGE;
        setup_editor_guides(&w,text,editor->selected);
    }
    if(!w.status) setup_graph(&w,custom?&custom->preview:&editor->grid,editor);
    if(!w.status) *used=w.writer.used;
    return w.status;
}
