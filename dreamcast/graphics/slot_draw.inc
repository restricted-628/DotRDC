/* Mode 15: the frame, line and cell clocks were frozen by ShSlot.
 * Source rectangles are in logical pixels, not PVR codebook coordinates. */
#include "slot_room.h"
#include <sh4zam/shz_trig.h>
typedef struct { int16_t x,y,w,h,u,v,s,t,kind,sheet; } slot_part_t;
extern const slot_part_t D_002B87A0[84];
extern const uint8_t D_002B8E30[16],slotLamps[17];
extern const int32_t D_002B8E40[17];
extern const char *D_00291130[];

static unsigned slot_byte(unsigned b) { return b<128 ? 2*b : 255; }

static void slot_quad(deck_writer_t *w,const pvr_poly_hdr_t *header,int size,
                      int x,int y,int dx,int dy,int u,int v,int s,int t,
                      uint32_t top,uint32_t bottom) {
    if(w->status || !dx || !dy) return;
    if(dx<0) { x+=dx; dx=-dx; int a=u; u=s; s=a; }
    if(dy<0) { y+=dy; dy=-dy; int a=v; v=t; t=a; }
    panel_quad_t q={x,y,dx,dy,{u,v,s,t},top,bottom,0};
    float uv=1.0f/size;
    w->status=emit_quad(&w->writer,q,header,uv,uv);
}

static uint32_t lamp_color(unsigned level) {
    unsigned c=slotLamps[level];
    return (c&254u)<<24 | slot_byte(c)*0x010101u;
}

static void slot_parts(deck_writer_t *w,const dotr_slot_materials_t *m,
                       const dotr_slot_frame_t *f,unsigned first) {
    for(unsigned i=first;i<84 && !w->status;++i) {
        slot_part_t a=D_002B87A0[i];
        if(a.x==-1) break;
        unsigned k=a.kind;
        uint32_t tint=0xffffffff;
        if(k>=4 && k<=8) {
            if(f->state!=1 || !(f->possible&(1u<<(k-4)))) continue;
            unsigned c=D_002B8E30[(f->tick>>1)&15];
            tint=slot_byte(c+4)<<24 | slot_byte(c+64)*0x010101u;
        } else if(k>=9 && k<=13) {
            if(!(f->available&(1u<<(k-9)))) continue;
        } else if(k>=17 && k<=21) {
            unsigned level=f->lines[k-17];
            if(!level) continue;
            if(level>16) { w->status=-ERANGE; return; }
            tint=lamp_color(level);
        } else if(k==14 || k==15) a.sheet=k-12;
        else if(k==2 || k==3) {
            a.sheet=4;
            if(k==3) { a.v+=4; a.t+=4; }
        }
        slot_quad(w,&m->sheet[a.sheet],a.sheet>=2 ? 64 : 256,a.x,a.y,a.w,a.h,
                  a.u,a.v,a.s,a.t,tint,tint);
        if(k==16 && !w->status) {
            pvr_vertex_t *v=(pvr_vertex_t *)(w->writer.packets+w->writer.used)-4;
            for(int n=0;n<4;++n) {
                v[n].u=(n&2 ? a.u : a.s)*0x1p-8f;
                v[n].v=(n&1 ? a.t : a.v)*0x1p-8f;
            }
        }
        if(k>=17)
            slot_quad(w,&m->lamp,256,a.x,a.y,a.w,a.h,a.u,a.v,a.s,a.t,tint,tint);
    }
}

static void slot_reel(deck_writer_t *w,const dotr_slot_materials_t *m,
                      const dotr_slot_bank_t *b,unsigned side) {
    const dotr_slot_reel_t *reel=&b->frame.reels[side];
    int x=156+112*side, shift=reel->angle%176;
    int u=reel->angle<176 ? 48 : 152, other=200-u;
    const uint32_t white=0xffffffff;
    slot_quad(w,m->sheet,256,x,48+shift,104,176,u,80,u+104,256,white,white);
    slot_quad(w,m->sheet,256,x,48,104,shift,other,256-shift,other+104,256,white,white);
    slot_quad(w,m->sheet,256,x,224+shift,104,176-shift,other,80,other+104,256-shift,white,white);
    for(unsigned i=0;i<4;++i) {
        const dotr_slot_card_t *c=&reel->cards[i];
        if(!c->height) continue;
        const dotr_slot_face_t *face=b->faces[4*side+i];
        if(!face || !face->refs || face->row!=c->card) { w->status=-ESTALE; return; }
        slot_quad(w,&face->header,128,x+4,c->y,96,c->height,0,c->top,128,c->bottom,white,white);
    }
    /* Fade to black at each end; do not apply the shade to the lamps. */
    static const int y[]={48,112,224,336,400};
    static const unsigned alpha[]={255,64,0,64,255};
    for(unsigned i=0;i<4;++i)
        slot_quad(w,&m->shade,1,x,y[i],104,y[i+1]-y[i],0,0,0,0,alpha[i]<<24,alpha[i+1]<<24);
}

static void slot_lights(deck_writer_t *w,const dotr_slot_materials_t *m,const dotr_slot_frame_t *f) {
    for(unsigned r=0;r<3;++r) for(unsigned j=0;j<3;++j) {
        unsigned level=f->cells[r][j];
        if(!level) continue;
        if(level>16) { w->status=-ERANGE; return; }
        uint32_t color=lamp_color(level);
        for(int k=0;k<4;++k) {
            int x=151+112*r+(k&1 ? 114 : 0),y=279-112*j+(k&2 ? 114 : 0);
            for(int add=0;add<2;++add)
                slot_quad(w,add?&m->lamp:&m->sheet[1],256,x,y,k&1?-57:57,k&2?-57:57,
                          68,57,125,114,color,color);
        }
    }
    slot_parts(w,m,f,53);
}

static void slot_flare(deck_writer_t *w,const pvr_poly_hdr_t *header,const dotr_slot_flare_t *p) {
    if(!p->divisions || !p->alpha || w->status) return;
    if(p->divisions>9) { w->status=-ERANGE; return; }
    unsigned count=4*p->divisions;
    panel_writer_t *a=&w->writer;
    size_t need=sizeof(*header)+3*count*sizeof(pvr_vertex_t);
    if(need>a->capacity-a->used) { w->status=-ENOSPC; return; }
    memcpy(a->packets+a->used,header,sizeof(*header));
    pvr_vertex_t *v=(void *)(a->packets+a->used+sizeof(*header));
    uint32_t center=slot_byte(p->alpha)<<24 | p->red<<16 | p->green<<8 | p->blue;
    uint32_t edge=p->edge_red<<16 | p->edge_green<<8 | p->edge_blue;
    pvr_vertex_t mid={.flags=PVR_CMD_VERTEX,.x=(int)p->x,.y=(int)p->y+16,.z=a->depth,.argb=center};
    pvr_vertex_t start=mid;
    start.x=(int)(p->x+p->radius);
    start.argb=edge;
    pvr_vertex_t prev=start;
    for(unsigned i=1;i<=count;++i) {
        pvr_vertex_t next=start;
        if(i<count) {
            shz_sincos_t t=shz_sincosu16((uint16_t)((65536*i+count/2)/count));
            next.x=(int)(p->x+p->radius*t.cos);
            next.y=(int)(p->y+p->radius*t.sin)+16;
        }
        *v++=mid;
        *v++=prev;
        prev=next;
        next.flags=PVR_CMD_VERTEX_EOL;
        *v++=next;
    }
    a->used+=need;
    a->last=NULL;
}

static void slot_reward(deck_writer_t *w,const dotr_deck_text_t *text,const dotr_slot_bank_t *b) {
    const dotr_slot_face_t *face=b->faces[12];
    unsigned kind=b->frame.dialog;
    if(kind!=12 && kind!=13) { w->status=-EINVAL; return; }
    if(!face || !face->refs || face->row!=b->frame.reward) { w->status=-ESTALE; return; }
    const char *label=D_00291130[kind];
    int width=24+12*(int)strlen(label);
    deck_box(w,143,76,346,296,1);
    deck_box(w,320-width/2,88,width,34,11);
    deck_caption(w,label,320,96,2,true,0xffffffff);
    slot_quad(w,&face->header,128,256,134,128,128,0,0,128,128,0xffffffff,0xffffffff);
    deck_message(w,text,320+face->row,320,274,322,true);
    deck_message(w,text,153,320,310,322,true);
    if(!w->status)
        w->status=emit_guide_tile(&w->writer,maple_A,309,338,&w->writer.materials->guide_buttons);
}

int dotr_slot_append(const dotr_gallery_bank_t *g,const dotr_slot_materials_t *m,
                     const dotr_slot_bank_t *b,dotr_field_packet_buffer_t *ui) {
    if(!g || !g->media.materials || !g->text.bound || !m || !b || !b->captured || !ui ||
       !ui->packets || ui->bytes>ui->capacity || (((uintptr_t)ui->packets|ui->bytes)&31u))
        return -EINVAL;
    const dotr_slot_frame_t *f=&b->frame;
    const dotr_duel_panel_materials_t *p=g->media.materials;
    deck_writer_t w={.writer={p,NULL,ui->packets,ui->capacity,ui->bytes,0,
                       0xffffff*0x1p-24f},.windows=&p->icons};
    slot_parts(&w,m,f,0);
    unsigned pulse=D_002B8E40[f->tick&15];
    int width=32-(pulse>>1);
    const guide_tile_t keys[]={maple_X,maple_Y,maple_B};
    for(int i=0;i<3 && !w.status;++i) if(f->reels[i].spinning) {
        int x=190+i*112+(pulse>>2),y=408+(pulse>>2);
        const guide_tile_t t=keys[i];
        panel_quad_t q={x,y,width,width,{t.u,t.v,t.u+t.width,t.v+t.height},0xffffffff,0xffffffff,0};
        w.status=emit_quad(&w.writer,q,&p->guide_buttons,1.0f/DUEL_GUIDE_WIDTH,1.0f/DUEL_GUIDE_HEIGHT);
        uint32_t color=slot_byte(3*pulse)<<24|0xc0ffff;
        slot_quad(&w,&m->eye,256,189+i*112,407,34,34,22,96,46,120,color,color);
    }
    for(unsigned r=0;r<3 && !w.status;++r) slot_reel(&w,m,b,r);
    if(f->flashing) slot_lights(&w,m,f);
    slot_parts(&w,m,f,22);
    for(unsigned i=0;i<3;++i) slot_flare(&w,&m->flare,&f->flares[i]);
    if(f->dialog && !w.status) slot_reward(&w,&g->text,b);
    if(!w.status) ui->bytes=w.writer.used;
    return w.status;
}
