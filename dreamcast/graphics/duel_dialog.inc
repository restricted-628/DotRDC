/* Shared duel and campaign popups. Reuse the panel's white digit CLUT:
 * play has no spare set of three deck-editor palette banks. */
#include "duel_dialog.h"

static int dialog_writer(deck_writer_t *w,dotr_deck_text_t *text,
                         const dotr_duel_panel_materials_t *m,dotr_field_packet_buffer_t *ui) {
    if(!m || !m->banner_font_bound || !ui || !ui->packets || ui->bytes>ui->capacity ||
       (((uintptr_t)ui->packets|ui->bytes)&31)) return -EINVAL;
    *w=(deck_writer_t){.writer={m,NULL,ui->packets,ui->capacity,ui->bytes,0,0xffffff*0x1p-24f},
                       .windows=&m->icons};
    text->bound=false;
    text->headers[2]=m->banner_font;
    return 0;
}

static void dialog_title(deck_writer_t *w,unsigned type,int center,int y,int width,int height) {
    const char *title=D_00291130[type];
    int tw=24+12*(int)strlen(title);
    deck_box(w,center-width/2-4,y,width,height,1);
    deck_box(w,center-tw/2,y+12,tw,36,11);
    deck_caption(w,title,center,y+20,2,true,0xffffffff);
}

static void dialog_choices(deck_writer_t *w,int y,unsigned yes,bool framed) {
    deck_caption(w,D_002BEF6F,234,y,2,true,yes?0xffffffff:0xff808080);
    deck_caption(w,D_002BEF73,406,y,2,true,yes?0xff808080:0xffffffff);
    if(framed) deck_border(w,(yes?234:406)-76,y-6,152,32,7,0xffffffff);
}

static void dialog_graves(deck_writer_t *w,const dotr_deck_text_t *t,const dotr_duel_modal_t *f) {
    int y=f->y;
    dialog_title(w,14,320,y+104,346,240);
    if(f->flags&128) deck_icon(w,duelIcons,f->players[f->side],296,y+158);
    else {
        for(unsigned i=0;i<2;++i) {
            int x=248+96*i;
            deck_icon(w,duelIcons,f->players[i],x,y+158);
            if(f->side!=i) deck_flash(w,x,y+158,48,24,72,true);
        }
    }
    deck_board(w,180,y+184,280,126);
    for(unsigned i=0;i<f->count;++i) {
        int top=y+187+24*i;
        if(f->rows[i].message) {
            deck_icon(w,duelIcons,f->rows[i].icon,183,top);
            deck_message(w,t,f->rows[i].message,207,top,250,false);
        }
        if(i==f->cursor) deck_border(w,183,top,274,24,7,0xffffffff);
    }
}

int dotr_duel_modal_append(const dotr_duel_panel_materials_t *m,const dotr_duel_modal_t *f,
                           const dotr_deck_art_t *art,dotr_field_packet_buffer_t *ui) {
    if(!f->active) return 0;
    deck_writer_t w;
    dotr_deck_text_t t;
    int rc=dialog_writer(&w,&t,m,ui);
    if(rc) return rc;
    int y=f->y;
    switch(f->type) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6:
        dialog_title(&w,f->type,320,y+128,346,f->type<2 ? 204 : 148);
        if(f->portrait>=0) {
            unsigned i=0;
            while(i<2 && m->portrait_rows[i]!=f->portrait) ++i;
            if(i==2) return -ENOENT;
            unsigned u=1024*i+8;
            panel_quad_t q={296,y+188,48,48,{u,8,u+640,520},0xffffffff,0xffffffff,0};
            if(!w.status) w.status=emit_quad(&w.writer,q,&m->portraits,0x1p-11f,0x1p-9f);
            deck_border(&w,296,y+188,48,48,4,0xffffffff);
        }
        if(f->type<2) deck_message(&w,&t,f->message,320,y+248,322,true);
        deck_icon(&w,duelIcons,190+f->prompt,312,y+(f->type<2?296:240));
        break;
    case 7:
        dialog_title(&w,7,320,y+148,564,152);
        for(unsigned i=0;i<2;++i) {
            int top=y+217+40*i;
            deck_message(&w,&t,115+i,62,top,210,false);
            deck_message(&w,&t,i?122:119,282,top,152,false);
            deck_message(&w,&t,i?121:120,442,top,136,false);
            deck_flash(&w,f->flags&(2u<<i)?442:282,top,136,22,72,true);
            if(i==f->selection) deck_border(&w,62,top,516,22,7,0xffffffff);
        }
        break;
    case 8:
        dialog_title(&w,8,320,y+159,346,130);
        deck_message(&w,&t,123,320,y+218,322,true);
        /* Surrender indicates focus by text brightness alone. */
        dialog_choices(&w,y+253,f->selection,false);
        break;
    case 9: case 10:
        if(!art) return -EINVAL;
        dialog_title(&w,f->type,320,y+76,460,296);
        deck_picture(&w,art,&f->picture,0);
        deck_message(&w,&t,f->message,320,y+276,420,true);
        deck_message(&w,&t,f->type==9?95:96,320,y+310,420,true);
        deck_icon(&w,duelIcons,190+f->prompt,312,y+336);
        break;
    case 11:
        dialog_title(&w,11,320,y+50,346,348);
        deck_message(&w,&t,f->message,320,y+302,322,true);
        deck_message(&w,&t,152,320,y+336,322,true);
        deck_icon(&w,duelIcons,190+f->prompt,312,y+362);
        break;
    case 14: dialog_graves(&w,&t,f); break;
    case 22:
        deck_box(&w,143,y+183,346,82,0);
        deck_message(&w,&t,f->message,320,y+195,322,true);
        dialog_choices(&w,y+229,f->selection,true);
        break;
    default: return -EINVAL;
    }
    if(!w.status) ui->bytes=w.writer.used;
    return w.status;
}

int dotr_duel_detail_append(const dotr_duel_panel_materials_t *m,const dotr_practice_after_t *f,
                            const dotr_deck_art_t *art,dotr_field_packet_buffer_t *ui) {
    deck_writer_t w;
    dotr_deck_text_t t;
    int rc=dialog_writer(&w,&t,m,ui);
    if(rc) return rc;
    w.y=512-8*(int)f->fade;
    deck_detail(&w,&t,&f->detail,art);
    if(!w.status) ui->bytes=w.writer.used;
    return w.status;
}

int dotr_duel_notice_append(const dotr_duel_panel_materials_t *m,const dotr_practice_after_t *f,
                            dotr_field_packet_buffer_t *ui) {
    deck_writer_t w;
    dotr_deck_text_t t;
    int rc=dialog_writer(&w,&t,m,ui);
    if(rc) return rc;
    const banner_font_line_t *name=banner_line(f->message);
    if(!name && (f->message>=2028 || !dotr_deck_messages[f->message].count)) return -ENODATA;
    int width=name ? name->width : dotr_deck_messages[f->message].width;
    int height=22;
    if(!name) {
        const deck_message_t *line=&dotr_deck_messages[f->message];
        for(unsigned i=0;i<line->count;++i)
            if(dotr_deck_tokens[line->offset+i]==127) height+=22;
    }
    int x=320+f->x, y=224+f->y;
    if(width>592) width=592;
    if(f->notice==16) {
        if(width<164) width=164;
        dialog_title(&w,16,x,y,width+24,height+72);
        y+=58;
    } else {
        int h=height+(f->notice==22?60:f->notice==21?52:24);
        if(f->notice>=20) y-=h/2;
        if(f->notice==22) { x=320; width=322; }
        deck_box(&w,x-width/2-16,y,width+24,h,0);
        if(f->notice==22) dialog_choices(&w,y+h-36,f->selection,true);
        y+=12;
    }
    deck_message(&w,&t,f->message,x,y,width,true);
    if(!w.status) ui->bytes=w.writer.used;
    return w.status;
}
