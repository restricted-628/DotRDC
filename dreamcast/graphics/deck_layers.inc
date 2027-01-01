/* The game owns all input, inventory and reveal clocks. These layers consume
 * the frozen frame only, including on a texture or packet-space retry. */
extern const char D_002BEF67[], D_002BEF6F[], D_002BEF73[], D_002BEFC3[], D_002BF002[];
typedef struct { uint16_t offset,count,width; } deck_message_t;
extern const deck_message_t dotr_deck_messages[2028];
extern const uint8_t dotr_deck_tokens[];

static void deck_message_ink(deck_writer_t *w,const dotr_deck_text_t *text,unsigned id,
                             int x,int y,unsigned width,bool center,unsigned ink) {
    if(w->status) return;
    /* The duel shares the HUD font. Modulate that white palette for dark
     * field labels, leaving the deck editor's own ink banks untouched. */
    const bool dark=!text->bound && ink==0;
    const uint32_t tint=dark ? 0xc0000000 : 0xffffffff;
    const banner_font_line_t *name=banner_line(id);
    if(name && !dark) {
        unsigned fit=name->width<width ? name->width : width;
        w->status=emit_font_line(&w->writer,&text->headers[ink],id,
                                 w->x+x-(center?(int)fit/2:0),w->y+y,width);
        return;
    }
    if(id>=2028) { w->status=-ERANGE; return; }
    /* Titles live in the banner table even when drawing their shadow.
     * Both token streams index the same glyphs on the duel atlas. */
    const deck_message_t line=name ?
        (deck_message_t){.offset=name->offset,.count=name->count,.width=name->width} :
        dotr_deck_messages[id];
    if(!line.count || !line.width) return;
    const uint8_t *tokens=(name ? duel_font_tokens : dotr_deck_tokens)+line.offset;
    unsigned lines=1;
    for(unsigned i=0;i<line.count;++i) lines+=tokens[i]==127;
    unsigned fit=line.width<width ? line.width : width;
    float sx=(float)(int)fit/(int)line.width, sy=lines*22>256 ? 256.0f/((int)lines*22) : 1;
    int left=w->x+x-(center?(int)fit/2:0);
    unsigned at=0,row=0;
    for(unsigned i=0;i<line.count && !w->status;++i) {
        unsigned token=tokens[i];
        if(token==127) { ++row; at=0; continue; }
        unsigned advance=token&128 ? 12 : 22;
        unsigned u=(token&127)%10*24*16, v=(token&127)/10*24*16;
        panel_quad_t q={left+(int)at*sx,w->y+y+(int)row*22*sy,(int)advance*sx,22*sy,
                         {u,v,u+advance*16,v+22*16},tint,tint,0};
        w->status=emit_quad(&w->writer,q,&text->headers[dark ? 2 : ink],0x1p-12f,0x1p-12f);
        at+=advance;
    }
}

static void deck_message(deck_writer_t *w,const dotr_deck_text_t *text,unsigned id,
                         int x,int y,unsigned width,bool center) {
    deck_message_ink(w,text,id,x,y,width,center,2);
}

static void deck_picture(deck_writer_t *w,const dotr_deck_art_t *art,
                         const dotr_native_picture_t *p,unsigned index) {
    if(w->status || !p->extent || p->left>=640 || p->left+p->extent<=0 ||
       p->top>=448 || p->top+p->extent<=0) return;
    if(!(art->ready&(1u<<index))) { w->status=-EAGAIN; return; }
    w->status=dotr_picture_append(art->frame,art->pins[index],p,
                                  w->writer.packets,w->writer.capacity,&w->writer.used);
    w->writer.last=NULL;
}

static void deck_box(deck_writer_t *w,int x,int y,int width,int height,unsigned style) {
    /* Window styles 0, 1 and 6 expand outside the content rectangle. */
    extern const uint8_t windowFrameOffsets[];
    const uint8_t *pad=windowFrameOffsets+style*4;
    deck_flash(w,x,y,width,height,sideColors[13*8]*sideColors[13*8+3]>>7,true);
    deck_border(w,x-pad[0],y-pad[2],width+pad[0]+pad[1],height+pad[2]+pad[3],style,0xffffffff);
}

static void deck_modal(deck_writer_t *w,const dotr_deck_text_t *text,
                       const dotr_deck_frame_t *f,const dotr_deck_art_t *art) {
    static const struct { int y,width,height; } boxes[]={
        {72,460,304},{93,460,262},{142,346,164},{65,460,318},
        {141,528,166},{141,564,166},{163,384,122}
    };
    const unsigned mode=f->mode;
    if(mode<7 || mode>13) { w->status=-EINVAL; return; }
    const unsigned n=mode-7;
    int y=boxes[n].y;
    int width=boxes[n].width;
    const char *title=mode<9 ? D_002BEF9D : mode==13 ? D_002BEF67 : D_002BF002;
    int tw=24;
    for(const char *s=title;*s;++s) {
        deck_cell_t c=deck_cell(windowFontGlyphs,74+*s-'A');
        tw+=c.u1-c.u0;
    }
    deck_box(w,316-width/2,y,width,boxes[n].height,1);
    deck_box(w,320-tw/2,y+12,tw,36,11);
    deck_caption(w,title,320,y+20,2,true,0xffffffffu);
    switch(mode) {
    case 7:
        deck_picture(w,art,&f->rewards[0],1);
        deck_message(w,text,320+f->rewards[0].row,320,y+200,436,true);
        deck_message(w,text,146,320,306,436,true);
        deck_caption(w,D_002BEF6F,205,340,2,true,f->selection?0xffffffff:0xff7f7f7f);
        deck_caption(w,D_002BEF73,435,340,2,true,f->selection?0xff7f7f7f:0xffffffff);
        break;
    case 8:
        if(f->selection==128)
            deck_message(w,text,f->step<3?320+f->rewards[f->step].row:147,320,y+60,436,true);
        for(unsigned i=0;i<3;++i) deck_picture(w,art,&f->rewards[i],i+1);
        break;
    case 9:
        deck_message(w,text,148,320,202,322,true);
        for(int i=0;i<8;++i) {
            int c=f->password[i];
            unsigned index=c>='a' ? c-'a' : 26+c-'0';
            if(index>=36) { w->status=-EBADMSG; return; }
            deck_cell_t cell=deck_cell(windowFontGlyphs,74+index);
            deck_glyph(w,cell,232+i*22,236,22,0xffffffffu);
        }
        deck_border(w,230+f->selection*22,231,26,28,7,0xffffffff);
        deck_key(w,DOTR_KEY_A,164,272);
        deck_key(w,DOTR_KEY_X,188,272);
        deck_message(w,text,170,234,272,88,true);
        deck_key(w,DOTR_KEY_B,316,272);
        deck_message(w,text,173,406,272,132,true);
        break;
    case 10:
        deck_picture(w,art,&f->rewards[0],1);
        deck_message(w,text,149,320,125,436,true);
        deck_message(w,text,320+f->rewards[0].row,320,321,436,true);
        break;
    default:
        deck_message(w,text,mode==13?124:139+mode,320,y+60,width-24,true);
        break;
    }
    if(mode>=10) deck_icon(w,duelIcons,190+f->prompt,312,y+boxes[n].height-28);
}

static void deck_library(deck_writer_t *w,const dotr_deck_frame_t *f) {
    w->x=f->scroll-640;
    deck_box(w,80,16,192,48,11);
    deck_caption(w,D_002BEFC3,176,31,2,true,0xffffffff);
    deck_box(w,16,16,64,20,5);
    deck_icon(w,duelIcons,203,18,18);
    deck_number(w,39,20,4,f->bag_total);
    deck_board(w,16,36,64,28);
    deck_icon(w,duelIcons,196,44,44);
    deck_box(w,8,64,288,318,7);
    for(int i=0;i<10;++i) {
        deck_number(w,55+24*i,69,1,i);
        deck_number(w,55+24*i,365,1,i);
        unsigned number=(i+f->digits[0])*10;
        for(int j=0;j<3;++j) {
            deck_number(w,33-j*9,91+28*i,1,number%10);
            number/=10;
        }
    }
    for(unsigned i=0;i<100;++i) {
        unsigned cell=f->cells[i];
        if(!cell) continue;
        unsigned type=cell&127;
        if(!type || type>6) { w->status=-EBADMSG; return; }
        deck_cell_t icon=deck_cell(duelIcons,219+type);
        deck_tile(w,icon,50+i%10*24,83+i/10*28,icon.u1-icon.u0,icon.v1-icon.v0,
                  cell&128 ? 0x60ffffff : 0xffffffff,8);
    }
    deck_border(w,43+24*f->digits[1],76+28*f->digits[2],28,34,6,0xffffffff);
    deck_box(w,296,64,16,318,12);
    deck_border(w,296,80+238*f->digits[0]/76,16,48,13,0xffffffff);
    deck_board(w,16,382,236,50);
    deck_icon(w,duelIcons,197,44,386);
    if(!f->mode) {
        deck_key(w,DOTR_KEY_L,20,40);
        deck_key(w,DOTR_KEY_R,20,387);
        deck_key(w,DOTR_KEY_B,20,408);
        deck_caption(w,D_002BEF93,44,413,1,false,0xffffffff);
    }
}

static void detail_fill(deck_writer_t *w,int x,int y,int width,int height,unsigned color) {
    if(w->status) return;
    const uint8_t *c=sideColors+color*8;
    const uint32_t rgb=0xff000000u | (c[2]<<16) | (c[1]<<8) | c[0];
    const panel_quad_t box={w->x+x,w->y+y,width,height,{0},rgb,rgb,0};
    w->status=emit_quad(&w->writer,box,&w->writer.materials->solid,0,0);
}

/* Use the card's highlight colour for the inset bevels. The deck list
 * and prompt boxes keep their independent blue frame palette. */
static void detail_board(deck_writer_t *w,unsigned color,int x,int y,int width,int height) {
    const uint8_t *ink=sideColors+8*color+4;
    uint32_t tint=0xff000000u;
    for(unsigned i=0;i<3;++i) {
        unsigned level=(ink[i]*255u+64u)>>7;
        tint|=(level>255 ? 255 : level)<<(8*i);
    }
    deck_border(w,x,y,width,height,9,tint);
}

/* Four stat digits fit the narrow column. Cost keeps the HUD spacing. */
static void detail_stat(deck_writer_t *w,int x,int y,unsigned columns,unsigned value,unsigned pitch) {
    if(!w->status)
        w->status=emit_number_spaced(&w->writer,w->x+x,w->y+y,columns,value,false,
                                     0xffffffffu,&w->writer.materials->digits,pitch);
}

static void detail_number(deck_writer_t *w,unsigned id) {
    char text[]="NUMBER 000";
    for(int i=9;i>=7;--i,id/=10) text[i]='0'+id%10;
    const int step=windowFontSizes[2];
    for(int i=0;i<10;++i) {
        if(text[i]==' ') continue;
        const unsigned glyph=i<6 ? text[i]-'A' : 26+text[i]-'0';
        deck_glyph(w,deck_cell(windowFontGlyphs,37+glyph),221+(i-5)*step,222,step,0xffffffffu);
    }
}

static void deck_basic(deck_writer_t *w,const dotr_deck_text_t *t,
                       const dotr_deck_frame_t *f,const dotr_deck_art_t *art) {
    const dotr_deck_card_t *c=&f->detail;
    const bool secret=f->detail_card==671;
    const unsigned color=secret ? 7 : c->color;
    unsigned kind=secret ? 1 : c->kind_icon;
    if(kind>25 || c->attr_icon>=9 || c->rank>12) { w->status=-EBADMSG; return; }
    deck_picture(w,art,&f->picture,0);
    deck_border(w,152,82,138,138,11,0xffffffff);
    detail_number(w,f->detail_card);
    deck_message_ink(w,t,154,29,53,48,false,0);
    detail_board(w,color,78,48,212,32);
    deck_icon(w,duelIcons,kind,82,52);
    deck_message(w,t,secret || c->monster ? kind+37 : kind+10,115,52,170,false);
    if(secret || c->monster) {
        for(int i=0;i<3;++i) {
            deck_message_ink(w,t,155+i,29,86+i*33,48,false,0);
            detail_board(w,color,78,81+i*33,72,32);
        }
        deck_icon(w,duelAttrIcons,secret?1:c->attr_icon,102,85);
        if(!secret) {
            detail_stat(w,82,119,4,c->attack,16);
            detail_stat(w,82,152,4,c->defense,16);
        }
        deck_message_ink(w,t,158,29,179,116,false,0);
        detail_board(w,color,26,201,124,38);
        for(int i=0;i<c->level;++i) deck_icon(w,duelIcons,31,29+16*(i%6),204+16*(i/6));
        if(!secret) deck_number(w,126,214,2,c->level);
        deck_message_ink(w,t,160,29,244,116,false,0);
        if(!secret && !w->status)
            w->status=emit_rank(&w->writer,c->rank,w->x+147,w->y+239);
        detail_board(w,color,180,239,110,32);
        if(!secret) deck_message(w,t,82+c->rank,191,245,96,false);
    }
    deck_message_ink(w,t,159,29,277,116,false,0);
    detail_board(w,color,180,272,110,32);
    deck_icon(w,duelIcons,216,187,280);
    if(!secret) detail_stat(w,207,277,3,c->cost,20);
}

static void deck_detail(deck_writer_t *w,const dotr_deck_text_t *t,
                        const dotr_deck_frame_t *f,const dotr_deck_art_t *art) {
    const int id=f->detail_card;
    if(id<0) return;
    const bool right=f->scroll<0;
    w->x=f->scroll+(right ? 640 : -320);
    const bool visible=id<854 && (!f->detail.empty || id==671);
    const unsigned color=id==671 ? 7 : visible ? f->detail.color : 2;
    if(color>=12) { w->status=-EBADMSG; return; }
    if(visible) {
        extern const uint8_t windowFrameOffsets[];
        const uint8_t *pad=windowFrameOffsets;
        detail_fill(w,20,46,278,260,color);
        deck_border(w,20-pad[0],46-pad[2],278+pad[0]+pad[1],260+pad[2]+pad[3],0,0xffffffff);
        detail_fill(w,39,16,240,30,color);
        deck_border(w,39,16,240,30,4,0xffffffff);
        const unsigned title=id==671 ? 320+id : f->detail.message;
        deck_message_ink(w,t,title,161,21,230,true,0);
        deck_message(w,t,title,159,19,230,true);
        switch(f->detail_page) {
        case 0: deck_basic(w,t,f,art); break;
        case 1: deck_message_ink(w,t,1174+id,28,48,262,false,0); break;
        case 2:
            for(unsigned i=0;i<f->equip_count && i<12;++i) {
                detail_board(w,color,28,48+i*26,262,26);
                deck_message(w,t,320+f->equip[i],33,50+i*26,254,false);
            }
            break;
        case 3:
            for(unsigned i=0,y=48;i<13;++i) if(f->abilities&(1u<<i)) {
                deck_icon(w,duelIcons,34+i,28,y+1);
                detail_board(w,color,54,y,236,26);
                deck_message(w,t,101+i,59,y+2,226,false);
                y+=26;
            }
            break;
        default: w->status=-ERANGE;
        }
    }
    int x=right ? 79 : 115;
    if(!t->bound) detail_fill(w,x,318,160,114,color);
    if(t->bound) deck_board(w,x,318,160,114);
    else detail_board(w,color,x,318,160,114);
    if(f->mode==1 || f->mode==6)
        deck_border(w,x+6,318+26*f->detail_page,146,32,6,0xffffffff);
    else deck_board(w,x+10,322+26*f->detail_page,142,28);
    for(unsigned i=0;i<4;++i) deck_message(w,t,163+i,x+14,325+26*i,134,false);
    if(!right && !f->mode) {
        deck_key(w,DOTR_KEY_L,53,331);
        deck_key(w,DOTR_KEY_R,53,409);
    } else if(t->bound && f->mode==1) {
        deck_key(w,DOTR_KEY_START,68,358);
        deck_caption(w,D_002BEFC3,78,379,1,true,0xffffffff);
    }
}

int dotr_deck_layer_append(const dotr_duel_panel_materials_t *m,const dotr_deck_text_t *text,
                           const dotr_deck_frame_t *f,const dotr_deck_art_t *art,unsigned layer,
                           void *packets,size_t capacity,size_t *used) {
    if(!m || !text || !text->bound || !f || !art || !packets || !used || *used>capacity ||
       (((uintptr_t)packets|*used)&31u) || f->depth>0xffffff) return -EINVAL;
    deck_writer_t w={.writer={m,NULL,packets,capacity,*used,0,(f->depth+1u)*0x1p-24f},.windows=&m->icons};
    switch(layer) {
    case DOTR_DECK_LIBRARY: deck_library(&w,f); break;
    case DOTR_DECK_DETAIL: deck_detail(&w,text,f,art); break;
    case DOTR_DECK_DIALOG: deck_modal(&w,text,f,art); break;
    default: return -EINVAL;
    }
    if(!w.status) *used=w.writer.used;
    return w.status;
}
