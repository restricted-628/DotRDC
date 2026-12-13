/* The two lists share the same shapes, fonts and sort controls. Positions
 * below are relative to the column, before clipping its horizontal slide. */
extern const char *const sortKeyNames[];
extern const char D_002BEF80[];
extern const char D_002BEF8D[], D_002BEF93[], D_002BEF98[], D_002BEF9D[], D_002BEFAB[];

static void deck_caption(deck_writer_t *w,const char *label,int x,int y,
                         unsigned font,bool center,uint32_t tint) {
    const int step=windowFontSizes[font*2];
    const bool fixed=font==1;
    int width=0;
    if(center)
        for(const char *s=label;*s;++s) {
            if(fixed) width+=step;
            else if(*s<'A' || *s>'Z') width+=step/2;
            else {
                deck_cell_t c=deck_cell(windowFontGlyphs,font*37+(*s-'A'));
                width+=c.u1-c.u0;
            }
        }
    x-=width/2;
    for(;*label && !w->status;++label) {
        if(*label<'A' || *label>'Z') {
            x+=fixed ? step : step/2;
            continue;
        }
        deck_cell_t c=deck_cell(windowFontGlyphs,font*37+(*label-'A'));
        const int size=c.u1-c.u0;
        deck_tile(w,c,x+(fixed ? (step-size)*0.5f : 0),y,size,c.v1-c.v0,tint,8);
        x+=fixed ? step : size;
    }
}

/* The frame styles used here have zero margins and an open center. */
static void deck_border(deck_writer_t *w,int x,int y,int width,int height,unsigned style,uint32_t tint) {
    const unsigned base=59+style*9;
    deck_cell_t tl=deck_cell(duelIcons,base),br=deck_cell(duelIcons,base+8);
    int xs[]={0,tl.u1-tl.u0,width-(br.u1-br.u0),width};
    int ys[]={0,tl.v1-tl.v0,height-(br.v1-br.v0),height};
    for(unsigned j=0;j<3;++j)
        for(unsigned i=0;i<3;++i)
            /* Custom Duel's 24 px focus frame is exactly two 12 px
             * corners tall. Omit collapsed strips, not inverted ones. */
            if((i!=1 || j!=1) && xs[i+1]!=xs[i] && ys[j+1]!=ys[j])
                deck_tile(w,deck_cell(duelIcons,base+j*3+i),x+xs[i],y+ys[j],
                          xs[i+1]-xs[i],ys[j+1]-ys[j],tint,0);
}

static void deck_board(deck_writer_t *w,int x,int y,int width,int height) {
    const uint8_t *ink=sideColors+2*8;
    const uint32_t tint=0xff000000u|((ink[2]*255u>>7)<<16)|((ink[1]*255u>>7)<<8)|(ink[0]*255u>>7);
    deck_border(w,x,y,width,height,9,tint);
}

static void deck_key(deck_writer_t *w,unsigned key,int x,int y) {
    if(!w->status)
        w->status=emit_guide_tile(&w->writer,*maple_button(key),w->x+x,w->y+y,
                                  &w->writer.materials->guide_buttons);
}

static void deck_flash(deck_writer_t *w,int x,int y,int width,int height,unsigned amt,bool dark) {
    const panel_quad_t box={w->x+x,w->y+y,width,height,{0},0,0,0};
    if(!w->status) w->status=emit_badge_pulse(&w->writer,box,amt,dark);
}

static void deck_sort(deck_writer_t *w,const dotr_deck_frame_t *f,unsigned side) {
    const dotr_deck_column_t *col=&f->columns[side];
    const int x=side ? 0 : 80;
    deck_board(w,x,64,240,48);
    for(unsigned i=0;i<10;++i) {
        int left=x+40+16*i;
        deck_icon(w,duelIcons,209+i,left,73);
        if(i==col->sort)
            deck_flash(w,left,73,16,16,col->secondary ? (255u*f->pulse)>>7 : f->pulse,col->secondary);
    }
    /* The right arrow is stored with reversed U endpoints. */
    for(unsigned i=0;i<2 && !w->status;++i) {
        const deck_cell_t a=deck_cell(duelIcons,207+i);
        if(a.slot!=6 && a.slot!=7) { w->status=-EBADMSG; return; }
        const panel_quad_t arrow={w->x+x+(i ? 202 : 14),69,24,24,
            {a.u0*16+8,a.v0*16+8,a.u1*16+8,a.v1*16+8},0xffffffff,0xffffffff,a.slot};
        w->status=emit_quad(&w->writer,arrow,&w->windows->images[a.slot-6],0x1p-12f,0x1p-12f);
    }
    if(!col->secondary) {
        deck_caption(w,sortKeyNames[col->sort],x+120,94,0,true,0xffffffffu);
        return;
    }
    /* The secondary legend subtracts the glyph, not a black rectangle.
     * Invert just its strip, add the masked ink, then restore polarity.
     * Keep the held window headers untouched for other rows and replays. */
    const panel_quad_t strip={w->x+x,94,240,16,{0},0xffffffffu,0xffffffffu,0};
    const pvr_poly_hdr_t *invert=&w->writer.materials->invert;
    if(!w->status) w->status=emit_quad(&w->writer,strip,invert,0,0);
    if(w->status) return;
    const dotr_duel_icon_materials_t *normal=w->windows;
    dotr_duel_icon_materials_t ink=*normal;
    for(unsigned i=0;i<DOTR_DUEL_WINDOWS_SURFACES;++i)
        ink.images[i].m2.blend_dst=PVR_BLEND_ONE;
    w->windows=&ink;
    deck_caption(w,sortKeyNames[col->sort],x+120,94,0,true,0xffffffffu);
    w->windows=normal;
    w->writer.last=NULL;
    if(!w->status) w->status=emit_quad(&w->writer,strip,invert,0,0);
}

int dotr_deck_title_append(const dotr_duel_panel_materials_t *m,const dotr_deck_frame_t *f,
                           void *packets,size_t capacity,size_t *used) {
    if(!m || !f || !packets || !used || *used>capacity ||
       (((uintptr_t)packets|*used)&31u) || f->depth>0xffffff) return -EINVAL;
    deck_writer_t w={.writer={m,NULL,packets,capacity,*used,0,(f->depth+1u)*0x1p-24f},
                     .windows=&m->icons,.x=f->scroll};
    for(int i=0;i<6;++i)
        deck_tile(&w,deck_cell(duelIcons,189),224+i*32,32,32,32,0xffffffffu,0);
    deck_border(&w,224,32,192,32,4,0xffffffffu);
    deck_wings(&w,224,32,192,3);
    deck_icon(&w,duelIcons,54,272,17);
    deck_caption(&w,D_002BEF80+2,320,39,2,true,0xffffffffu);
    deck_flash(&w,432,16,128,48,sideColors[12*8]*sideColors[12*8+3]>>7,true);
    deck_border(&w,432,16,128,48,11,0xffffffffu);
    deck_icon(&w,duelIcons,233,474,24);
    deck_icon(&w,duelIcons,216,444,42);
    deck_number(&w,464,44,4,f->deck_cost);
    deck_icon(&w,duelIcons,205,508,42);
    deck_number(&w,528,44,2,f->deck_count);
    if(!w.status) *used=w.writer.used;
    return w.status;
}

static void deck_top(deck_writer_t *w,const dotr_deck_frame_t *f,unsigned side,bool active) {
    if(!side) {
        /* Original style 12 subtracts the same intensity at both edges. */
        deck_flash(w,16,16,192,48,sideColors[12*8]*sideColors[12*8+3]>>7,true);
        deck_border(w,16,16,192,48,11,0xffffffffu);
        deck_caption(w,D_002BEF8D,112,31,2,true,0xffffffffu);
        deck_flash(w,16,64,64,20,sideColors[12*8]*sideColors[12*8+3]>>7,true);
        deck_border(w,16,64,64,20,5,0xffffffffu);
        deck_icon(w,duelIcons,203,18,66);
        deck_number(w,39,68,4,f->bag_total);
    } else {
        deck_border(w,240,16,64,68,11,0xffffffffu);
        /* The two slots are an atlas, not controller numbers. Never use
         * a previous deck's portrait while the selected row is absent. */
        if(dotr_deck_portrait_visible(f) && !w->status) {
            const dotr_duel_panel_materials_t *m=w->writer.materials;
            unsigned slot=0;
            while(slot<2 && m->portrait_rows[slot]!=f->portrait_row) ++slot;
            if(slot==2) { w->status=-ENOENT; return; }
            unsigned u=slot*1024+8;
            const panel_quad_t pic={w->x+DOTR_DECK_PORTRAIT_X,21,DOTR_DECK_PORTRAIT_WIDTH,58,
                                    {u,8,u+640,520},0xffffffff,0xffffffff,0};
            w->status=emit_quad(&w->writer,pic,&m->portraits,0x1p-11f,0x1p-9f);
        }
        deck_border(w,245,21,54,58,4,0xffffffffu);
    }
    deck_board(w,side ? 240 : 16,84,64,28);
    if(active) deck_key(w,DOTR_KEY_L,side ? 276 : 20,91);
    deck_icon(w,duelIcons,196,side ? 244 : 44,92);
    deck_sort(w,f,side);
}

static void deck_bottom(deck_writer_t *w,const dotr_deck_frame_t *f,unsigned side,bool active) {
    const dotr_deck_column_t *col=&f->columns[side];
    const int page=side ? 8 : 252;
    deck_board(w,side ? 68 : 16,382,236,50);
    deck_board(w,page,382,60,50);
    const panel_quad_t line={w->x+page+10,406,40,1,{0},0xffa0a0a0,0xffa0a0a0,0};
    if(!w->status) w->status=emit_quad(&w->writer,line,&w->writer.materials->solid,0,0);
    const unsigned digits=side ? 2 : 3;
    const int number=page+30-(int)(digits*windowFontSizes[2]/2);
    deck_number(w,number,390,digits,col->first+col->selected+1);
    deck_number(w,number,413,digits,col->count);
    deck_icon(w,duelIcons,197,side ? 244 : 44,386);
    if(active) {
        deck_key(w,DOTR_KEY_R,side ? 276 : 20,387);
        deck_key(w,DOTR_KEY_B,side ? 276 : 20,408);
        deck_caption(w,f->mode==2 || f->mode==5 ? D_002BEF93 : D_002BEF98,
                     side ? 241 : 44,413,1,false,0xffffffffu);
        if(!side && f->can_reincarnate && f->pulse)
            deck_caption(w,D_002BEF9D,164,401,0,true,((f->pulse*255u+64u)>>7)<<24|0xffffffu);
    }
    if(side) {
        if(active) deck_key(w,DOTR_KEY_START,87,384);
        deck_caption(w,D_002BEFAB,114,388,1,false,0xffffffffu);
        for(unsigned i=0;i<3;++i)
            deck_tile(w,deck_cell(duelIcons,227+i),88+i*48,404,24,24,
                      f->deck==i ? 0xffffffffu : 0xff606060u,8);
    }
}

int dotr_deck_chrome_append(const dotr_duel_panel_materials_t *m,const dotr_deck_frame_t *f,
                            unsigned side,bool footer,void *packets,size_t capacity,size_t *used) {
    if(!m || !f || side>1 || !packets || !used || *used>capacity ||
       (((uintptr_t)packets|*used)&31u) || f->depth>0xffffff) return -EINVAL;
    const dotr_deck_column_t *col=&f->columns[side];
    if(!col->visible || col->x>=648 || col->x<=-312) return 0;
    if(col->sort>=10 || col->selected>=DOTR_DECK_ROWS || f->deck>=3 || f->pulse>128)
        return -ERANGE;
    deck_writer_t w={
        .writer={m,NULL,packets,capacity,*used,0,(f->depth+1u)*0x1p-24f},
        .windows=&m->icons,.x=col->x-8,
    };
    const bool active=dotr_gallery_context(6,0,f->mode)==(side ? DOTR_PAD_DECK : DOTR_PAD_TRUNK);
    if(footer) deck_bottom(&w,f,side,active);
    else deck_top(&w,f,side,active);
    if(!w.status) *used=w.writer.used;
    return w.status;
}
