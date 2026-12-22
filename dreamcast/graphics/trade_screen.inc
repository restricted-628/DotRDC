/* Trade uses the same window and font generations as Deck Edit. The second
 * column mirrors placements, never the text or the underlying card data. */
#include "gallery_bank.h"
extern const char D_002BF00B[],D_002BF024[],D_002BF02D[],D_002BF030[],D_002BF040[];

static void trade_head(deck_writer_t *w,const dotr_trade_frame_t *trade,
                       const dotr_deck_frame_t *f,unsigned side) {
    const dotr_trade_list_t *list=&trade->lists[side];
    const dotr_trade_controls_t *p=&trade->prompts.ports[side];
    const char *labels[]={D_002BEF8D,D_002BF00B+6,D_002BF00B+14};
    int player=side?576:16, box=side?432:64, bag=side?560:16;
    deck_box(w,player,16,48,48,11);
    deck_number(w,player+9,31,1,side+1);
    deck_caption(w,"P",player+25,31,2,false,0xffffffff);
    deck_box(w,box,16,140,44,6);
    deck_caption(w,D_002BF024+3,box+72,21,1,true,0xffffffff);
    for(unsigned i=0;i<2;++i) {
        int center=box+36+72*i;
        deck_caption(w,labels[i+1],center,35,1,true,0xffffffff);
        deck_number(w,center-2*windowFontSizes[2],49,4,trade->lists[side^i].offered_total);
    }
    deck_border(w,bag,64,64,20,5,0xffffffff);
    deck_icon(w,duelIcons,203,bag+2,66);
    deck_number(w,bag+23,68,4,f->bag_total);
    w->x=320*side;
    deck_sort(w,f,side);
    w->x=0;
    int page=side?328:252, groups=side?388:16;
    deck_board(w,page,382,60,50);
    if(list->count) {
        deck_number(w,page+12,390,3,list->first+p->row+1);
        deck_number(w,page+12,413,3,list->count);
    }
    deck_board(w,groups,382,236,50);
    deck_key(w,DOTR_KEY_B,groups+8,408);
    deck_caption(w,D_002BEF98,groups+30,413,1,false,0xffffffff);
    for(unsigned i=0;i<3;++i)
        deck_caption(w,labels[i],groups+158,387+14*i,1,true,p->group==i?0xffffffff:0xff808080);
}

static void trade_card(deck_writer_t *w,const dotr_deck_text_t *text,
                       const dotr_trade_row_t *r,const dotr_deck_card_t *c,
                       unsigned side,unsigned row,bool importing) {
    if(c->empty || w->status) return;
    if(c->kind_icon>25 || c->attr_icon>=9 || c->rank>12) { w->status=-EBADMSG; return; }
    w->x=8+320*side;
    w->y=112+54*row;
    if(r->is_new) deck_icon(w,duelIcons,245,side?264:8,7);
    else deck_number(w,side?264:8,7,3,c->card);
    if(c->monster && c->rank>0) {
        unsigned rank=c->rank-1,marks=rank%3+1;
        int x=side?232:40,other=side?x:x+16;
        deck_icon(w,duelIcons,198+rank/3,x,3);
        if(marks&1) deck_icon(w,duelIcons,202,other,3);
        if(marks&2) {
            deck_icon(w,duelIcons,202,side?x+16:x,3);
            deck_icon(w,duelIcons,202,other,19);
        }
    }
    deck_icon(w,duelIcons,c->kind_icon,side?276:4,26);
    deck_icon(w,duelAttrIcons,c->attr_icon,side?250:30,26);
    if(c->monster) {
        int level=side?207:56, power=side?3:248;
        deck_icon(w,duelIcons,215,level,35);
        deck_number(w,level+22,37,2,c->level);
        deck_icon(w,duelIcons,211,power,3);
        deck_number(w,power+16,5,4,c->attack);
        deck_icon(w,duelIcons,212,power,19);
        deck_number(w,power+16,21,4,c->defense);
    }
    int cost=side?150:104, qty=side?102:173, name=side?56:72;
    deck_icon(w,duelIcons,216,cost,35);
    deck_number(w,cost+22,37,3,c->cost);
    deck_icon(w,duelIcons,r->full?204:203,qty,35);
    deck_number(w,qty+19,37,1,r->available);
    if(r->offered) {
        int x=side?0:232;
        deck_box(w,x,35,72,16,7);
        deck_caption(w,importing?D_002BF02D:D_002BF030,x+12,37,1,false,0xffffffff);
        deck_number(w,x+48,37,1,r->offered);
    }
    deck_board(w,name,3,176,32);
    for(unsigned i=0;i<3;++i)
        deck_message_ink(w,text,c->message,name+6-i,9-i,168,false,i);
    if(!r->available) deck_flash(w,0,0,304,54,64,true);
    w->x=w->y=0;
}

static void trade_modal(deck_writer_t *w,const dotr_deck_text_t *t,
                        const dotr_trade_frame_t *f,int message) {
    bool exit=message==126,notice=message==128;
    int y=exit?131:notice?163:142;
    deck_flash(w,0,0,640,448,64,true);
    deck_box(w,160,y,320,448-y*2,1);
    deck_caption(w,exit?D_002BEF98:notice?D_002BF040:D_002BF00B,320,y+12,2,true,0xffffffff);
    deck_message(w,t,message,320,y+52,296,true);
    if(notice) return;
    int buttons=exit?281:270;
    deck_message(w,t,127,320,buttons-34,296,true);
    deck_caption(w,D_002BEF6F,240,buttons,2,true,f->selection?0xffffffff:0xff808080);
    deck_caption(w,D_002BEF73,400,buttons,2,true,f->selection?0xff808080:0xffffffff);
}

int dotr_trade_append(const dotr_gallery_bank_t *b,dotr_field_packet_buffer_t *ui) {
    if(!b || b->mode!=8 || !b->owner || !b->text.bound || !b->media.materials || !ui ||
       !ui->packets || ui->bytes>ui->capacity || (((uintptr_t)ui->packets|ui->bytes)&31u))
        return -EINVAL;
    const dotr_trade_frame_t *trade=&b->view.trade;
    const dotr_duel_panel_materials_t *m=b->media.materials;
    deck_writer_t w={.writer={m,NULL,ui->packets,ui->capacity,ui->bytes,0,
                     (int)(trade->prompts.depth+1u)*0x1p-24f},.windows=&m->icons};
    setup_background(&w,3);
    setup_panel(&w,224,32,192,32,3,4);
    deck_caption(&w,D_002BF00B,320,39,2,true,0xffffffff);
    for(unsigned side=0;side<2 && !w.status;++side) {
        const dotr_trade_list_t *list=&trade->lists[side];
        const dotr_deck_frame_t *f=&b->view.panes[side];
        if(f->columns[side].sort>=10 || trade->prompts.ports[side].group>2) return -ERANGE;
        trade_head(&w,trade,f,side);
        for(unsigned i=0;i<5 && !w.status;++i) {
            dotr_field_packet_buffer_t part={ui->packets,ui->capacity,w.writer.used};
            w.status=dotr_deck_row_begin(&b->colors,&m->icons,f,side,i,&part);
            w.writer.last=NULL;
            w.writer.used=part.bytes;
            trade_card(&w,&b->text,&list->rows[i],&f->columns[side].cards[i],side,i,
                       trade->prompts.ports[side].group==2);
        }
        if(!w.status)
            w.status=dotr_trade_prompts_append(m,&trade->prompts,side,ui->packets,
                                               ui->capacity,&w.writer.used);
        w.writer.last=NULL;
        if(!w.status && list->detail_x) {
            deck_flash(&w,320*side,0,320,448,list->detail_alpha,true);
            dotr_deck_art_t art=b->art;
            art.pins[0]=art.pins[side];
            art.ready=(art.ready>>side)&1;
            deck_detail(&w,&b->text,f,&art);
            w.x=0;
        }
        if(!w.status && list->ready) {
            int cx=160+320*side;
            deck_flash(&w,cx-160,0,320,448,64,true);
            deck_box(&w,cx-72,206,144,36,11);
            deck_caption(&w,D_002BF03A,cx,214,2,true,0xffffffff);
        }
    }
    if(!w.status && trade->exit) trade_modal(&w,&b->text,trade,126);
    if(!w.status && trade->confirm) trade_modal(&w,&b->text,trade,125);
    if(!w.status && trade->notice) trade_modal(&w,&b->text,trade,128);
    if(!w.status) ui->bytes=w.writer.used;
    return w.status;
}
