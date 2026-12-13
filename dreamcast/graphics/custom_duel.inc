/* Custom Duel: two independent cursors over one frozen settings screen.
 * All geometry below is in the visible 640x448 area. */
extern const char D_002BF03A[],D_002BF047[],D_002BF04E[],D_002BF051[],D_002BF056[];
extern const char D_002BF05B[],D_002BF062[],D_002BF066[];

static void setup_background(deck_writer_t *w,unsigned index) {
    const uint8_t *colors=sideColors+8*index;
    for(int i=0;i<2 && !w->status;++i) {
        const uint8_t *l=colors+4*i,*r=colors+4*(1-i);
        uint32_t left=0xff000000u|(l[2]<<16)|(l[1]<<8)|l[0];
        uint32_t right=0xff000000u|(r[2]<<16)|(r[1]<<8)|r[0];
        panel_quad_t q={320*i,0,320,448,{0},left,right,0};
        w->status=emit_quad(&w->writer,q,&w->writer.materials->solid,0,0);
        if(!w->status) {
            /* This full-height strip shades across X, not Y. */
            pvr_vertex_t *end=(pvr_vertex_t *)(w->writer.packets+w->writer.used);
            end[-3].argb=right;
            end[-2].argb=left;
        }
    }
}

static void custom_background(deck_writer_t *w) {
    setup_background(w,4);
    setup_panel(w,224,32,192,32,2,4);
    deck_caption(w,D_002BF047,320,39,2,true,0xffffffff);
    deck_caption(w,D_002BF04E,320,70,2,true,0xffffffff);
}

static void custom_face(deck_writer_t *w,const dotr_duel_panel_materials_t *m,
                        int row,int x,int y,bool bright) {
    if(w->status || row==-1) return;
    if(!m) m=w->writer.materials;
    int slot=m->portrait_rows[0]==row ? 0 : m->portrait_rows[1]==row ? 1 : -1;
    if(slot<0) { w->status=-ENOENT; return; }
    unsigned u=slot*1024+8;
    uint32_t shade=bright ? 0xffffffffu : 0xff606060u;
    panel_quad_t q={x,y,48,48,{u,8,u+640,520},shade,shade,0};
    w->status=emit_quad(&w->writer,q,&m->portraits,0x1p-11f,0x1p-9f);
}

static void custom_panel(deck_writer_t *w,const dotr_deck_text_t *t,
                         const dotr_setup_player_t *p,unsigned side,bool solo,
                         const dotr_duel_panel_materials_t *const *faces) {
    int x=side ? 320 : 16;
    if(p->active_deck>=3 || p->deck>=3 || p->kind>=26) { w->status=-ERANGE; return; }
    deck_icon(w,duelIcons,243+side,x+(side?272:0),64);
    setup_panel(w,x+32,64,240,32,side,11);
    deck_message(w,t,p->name_message,x+64,69,200,false);
    setup_panel(w,x,96,304,128,side,4);
    deck_flash(w,x+13,101,278,94,64,true);
    if(p->leader!=999) {
        deck_border(w,x+17,105,110,86,11,0xffffffff);
        deck_icon(w,duelIcons,233,x+25,113);
        deck_icon(w,duelIcons,227+p->active_deck,x+36,132);
        deck_icon(w,duelIcons,216,x+32,164);
        deck_number(w,x+53,165,4,p->cost);
        custom_face(w,faces[p->active_deck],p->portraits[p->active_deck],x+74,110,true);
        deck_border(w,x+74,110,48,48,4,0xffffffff);
        deck_message(w,t,p->leader_message,x+129,107,156,false);
        deck_icon(w,duelIcons,p->kind,x+129,135);
        deck_message(w,t,p->kind+37,x+155,135,138,false);
        if((solo || p->leader_ability) && p->rank>=0 && p->rank<13) {
            if(p->rank) {
                const unsigned rank=p->rank-1, marks=rank%3+1;
                const deck_cell_t mark=deck_cell(duelIcons,202);
                deck_tile(w,deck_cell(duelIcons,198+rank/3),x+129,165,12,12,0xffffffff,8);
                if(marks&1) deck_tile(w,mark,x+141,165,12,12,0xffffffff,8);
                if(marks&2) {
                    deck_tile(w,mark,x+129,165,12,12,0xffffffff,8);
                    deck_tile(w,mark,x+141,177,12,12,0xffffffff,8);
                }
            }
            deck_message(w,t,82+p->rank,x+155,165,138,false);
        }
    }
    deck_border(w,x+20,198,112,20,5,0xffffffff);
    deck_icon(w,duelIcons,246,x+22,200);
    deck_number(w,x+62,202,4,p->life);
    deck_border(w,x+148,198,60,20,5,0xffffffff);
    deck_icon(w,duelIcons,215,x+150,200);
    deck_number(w,x+172,202,2,p->charge);
    if(!solo) deck_caption(w,p->show_cards?D_002BF051:D_002BF056,x+256,202,0,true,0xffffffff);
}

static void custom_help(deck_writer_t *w,int x,int y,int width,bool top) {
    deck_board(w,x,y,width,52);
    int center=x+width/2;
    deck_key(w,DOTR_KEY_A,center-106,y+5);
    deck_key(w,DOTR_KEY_X,center-88,y+5);
    deck_caption(w,D_002BF05B,center-78,y+32,1,true,0xffffffff);
    deck_key(w,DOTR_KEY_B,center+(top?-8:60),y+5);
    deck_caption(w,top?D_002BEF98:D_002BEF93,center+(top?0:68),y+32,1,true,0xffffffff);
    if(top) {
        deck_key(w,DOTR_KEY_START,center+70,y+5);
        deck_caption(w,D_002BF03A,center+78,y+32,1,true,0xffffffff);
    }
}

static void custom_menu(deck_writer_t *w,const dotr_deck_text_t *t,const dotr_custom_frame_t *f,
                        unsigned side,const dotr_duel_panel_materials_t *const *faces) {
    const dotr_setup_player_t *p=&f->players[side];
    int x=side?320:16;
    int state=p->menu&0xf0, item=p->menu&15;
    if(state==0x20) {
        int cx=side?480:160;
        deck_box(w,cx-72,306,144,36,11);
        deck_caption(w,D_002BF03A,cx,314,2,true,0xffffffff);
        return;
    }
    if(item>7 || (state!=0 && state!=0x10 && state!=0x30)) {
        w->status=-ERANGE;
        return;
    }
    if(state!=0x10 || item>=5) {
        int width=f->opponent?602:298;
        setup_panel(w,x,230,width,194,side,11);
        for(int i=0;i<2;++i) for(int j=0;j<5;++j) {
            unsigned option=f->items[i][j];
            if(option==255 || (option==7 && !p->can_edit)) continue;
            if(option>7) { w->status=-ERANGE; return; }
            int cx=x+(f->opponent?width/3*(i+1):width/2);
            int y=230+(f->opponent?32+j*32:26+j*20);
            deck_message(w,t,129+option,cx,y,172,true);
            if(item==(int)option)
                deck_border(w,cx-98,y-4,190,f->opponent?26:24,6,0xffffffff);
        }
        custom_help(w,x+32,363,width-58,true);
        return;
    }
    x+=14;
    int width=f->opponent?580:276, cx=x+width/2;
    setup_panel(w,x,273,width,150,side,11);
    deck_box(w,cx-89,241,178,32,4);
    deck_message(w,t,129+item,cx,246,154,true);
    if(!item) {
        for(int i=0;i<3;++i) {
            int bx=x+width*(i+1)/4-24;
            deck_icon(w,duelIcons,227+i,bx+4,284);
            custom_face(w,faces[i],p->portraits[i],bx,311,p->deck==i);
            if(!(p->playable&(1u<<i))) deck_flash(w,bx,311,48,48,64,true);
            deck_border(w,bx,311,48,48,p->deck==i?4:7,0xffffffff);
        }
    } else if(item<=2) {
        bool life=item==1;
        int d=life?56:30;
        deck_border(w,cx-d,311,d*2,20,5,0xffffffff);
        deck_icon(w,duelIcons,life?246:215,cx-d+2,313);
        deck_number(w,cx-(life?14:6),315,life?4:2,life?p->pending_life:p->pending_charge);
        deck_key(w,DOTR_KEY_L,cx-d-24,313);
        deck_key(w,DOTR_KEY_R,cx+d+8,313);
    } else {
        bool on=item==3?p->pending_ability:p->pending_cards;
        deck_caption(w,item==3?D_002BF066:D_002BF056,cx-62,315,0,true,on?0xff808080:0xffffffff);
        deck_caption(w,item==3?D_002BF062:D_002BF051,cx+62,315,0,true,on?0xffffffff:0xff808080);
    }
    custom_help(w,x+18,363,width-36,false);
}

int dotr_custom_append(const dotr_duel_panel_materials_t *m,const dotr_deck_text_t *text,
                       const dotr_custom_frame_t *f,const dotr_duel_panel_materials_t *const faces[6],
                       void *packets,size_t capacity,size_t *used) {
    if(!m || !text || !text->bound || !f || !faces || !packets || !used || *used>capacity ||
       (((uintptr_t)packets|*used)&31u) || f->opponent>4 || (f->edit_map && f->choose_map))
        return -EINVAL;
    deck_writer_t w={.writer={m,NULL,packets,capacity,*used,0,0xfffff9u*0x1p-24f},
                     .windows=&m->icons};
    custom_background(&w);
    for(unsigned i=0;i<2 && !w.status;++i)
        custom_panel(&w,text,&f->players[i],i,f->opponent!=0,faces+i*3);
    if(!w.status && (f->choose_map || f->edit_map)) {
        w.status=dotr_setup_map_append(m,text,f,NULL,packets,capacity,&w.writer.used);
        w.writer.last=NULL;
    } else {
        for(unsigned i=0;i<(f->opponent?1u:2u) && !w.status;++i)
            custom_menu(&w,text,f,i,faces+i*3);
    }
    if(!w.status && f->exit) {
        deck_flash(&w,0,0,640,448,64,true);
        deck_box(&w,160,148,320,152,1);
        deck_caption(&w,D_002BEF98,320,162,2,true,0xffffffff);
        deck_message(&w,text,145,320,202,296,true);
        deck_caption(&w,D_002BEF6F,240,264,2,true,f->yes?0xffffffff:0xff808080);
        deck_caption(&w,D_002BEF73,400,264,2,true,f->yes?0xff808080:0xffffffff);
    }
    if(!w.status) *used=w.writer.used;
    return w.status;
}
