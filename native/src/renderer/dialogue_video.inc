#include "starter_card_assets.h"
/* Transient dialogue resources share the sole producer's render-ticket fence. */
static pvr_mem_reservation_t dialogue_reservation;
static pvr_txr_surface_t dialogue_surfaces[DIALOGUE_TEXTURE_COUNT];
static pvr_poly_hdr_t dialogue_headers[DIALOGUE_TEXTURE_COUNT],dialogue_maple_header;
static bool dialogue_renderer_init(bool font_only) {
    size_t offsets[DIALOGUE_TEXTURE_COUNT],bytes;
    unsigned count=font_only?1:DIALOGUE_TEXTURE_COUNT;
    const pvr_txr_surface_format_t formats[]={PVR_TXR_SURFACE_PAL4BPP,PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_PAL8BPP,PVR_TXR_SURFACE_ARGB1555};
    for(unsigned i=0;i<count;++i) {
        const dialogue_asset_t *a=&dialogue_assets[i];
        if(pvr_txr_surface_init(&dialogue_surfaces[i],a->width,a->height,formats[i],PVR_TXR_SURFACE_TWIDDLED,false)<0
           || dialogue_surfaces[i].byte_size!=a->bytes)return false;
    }
    if(pvr_txr_surface_plan_reservation(dialogue_surfaces,count,32,offsets,&bytes)<0
       || pvr_mem_reservation_alloc(&dialogue_reservation,bytes)<0)return false;
    for(unsigned i=0;i<count;++i) {
        const dialogue_asset_t *a=&dialogue_assets[i];
        if(pvr_txr_surface_bind_reservation(&dialogue_surfaces[i],&dialogue_reservation,offsets[i])<0
           || !load_direct(a->path,a->bytes,a->crc,dialogue_surfaces[i].vram))return false;
        unsigned format=pvr_txr_surface_pvr_format(&dialogue_surfaces[i]);
        if(i==0)format|=PVR_TXRFMT_4BPP_PAL(34);
        if(i==1 || i==3)format|=PVR_TXRFMT_8BPP_PAL(a->bank);
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,format,a->width,a->height,dialogue_surfaces[i].vram,PVR_FILTER_NONE);
        c.gen.culling=PVR_CULLING_NONE;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        if(i==2) {c.blend.src=PVR_BLEND_SRCALPHA;c.blend.dst=PVR_BLEND_ONE;c.depth.write=PVR_DEPTHWRITE_DISABLE;}
        pvr_poly_compile(&dialogue_headers[i],&c);
    }
    if(pvr_set_pal_entries(544,dialogue_palette,16)<0 ||
       (!font_only&&pvr_set_pal_entries(256,selim_palette,256)<0))return false;
    texture_header(&dialogue_maple_header,PVR_LIST_TR_POLY,dialogue_surfaces[0].vram,
        pvr_txr_surface_pvr_format(&dialogue_surfaces[0])|PVR_TXRFMT_4BPP_PAL(MAPLE_BUTTON_PALETTE_BANK),DIALOGUE_FONT_WIDTH,DIALOGUE_FONT_HEIGHT);
    if(pvr_set_pal_entries(MAPLE_BUTTON_PALETTE_BANK*16,maple_button_palette,16)<0)return false;
    dialogue_resident=true;dialogue_font_only=font_only;
    printf("DOTR DIALOGUE READY bytes=%lu free_vram=%lu\n",(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static void dialogue_renderer_release(void) {
    release_surfaces("dialogue",dialogue_surfaces,dialogue_font_only?1:DIALOGUE_TEXTURE_COUNT,&dialogue_reservation);
    memset(dialogue_headers,0,sizeof(dialogue_headers));dialogue_resident=false;dialogue_ui_palette_resident=false;
}
static pvr_mem_reservation_t cards_reservation;
static pvr_txr_surface_t cards_surfaces[3];
static pvr_poly_hdr_t cards_headers[3];
static bool dialogue_cards_init(void) {
    size_t offsets[3],bytes;
    for(unsigned i=0;i<3;++i)
        if(pvr_txr_surface_init(&cards_surfaces[i],256,512,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0)return false;
    if(pvr_txr_surface_plan_reservation(cards_surfaces,3,32,offsets,&bytes)<0 || pvr_mem_reservation_alloc(&cards_reservation,bytes)<0)return false;
    for(unsigned i=0;i<3;++i) {
        unsigned deck=dialogue_state()->deck_choices[i];assert(deck<17);
        const starter_card_asset_t *a=&starter_cards[deck];
        if(pvr_txr_surface_bind_reservation(&cards_surfaces[i],&cards_reservation,offsets[i])<0
           || !load_direct(a->path,a->bytes,a->crc,cards_surfaces[i].vram))return false;
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,pvr_txr_surface_pvr_format(&cards_surfaces[i]),256,512,cards_surfaces[i].vram,PVR_FILTER_BILINEAR);
        c.gen.culling=PVR_CULLING_NONE;c.depth.write=PVR_DEPTHWRITE_DISABLE;c.txr.uv_clamp=PVR_UVCLAMP_UV;
        pvr_poly_compile(&cards_headers[i],&c);
    }
    dialogue_cards_resident=true;
    printf("DOTR STARTER CARDS READY bytes=%lu free_vram=%lu\n",(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static void dialogue_cards_release(void) {
    release_surfaces("starter-cards",cards_surfaces,3,&cards_reservation);
    memset(cards_headers,0,sizeof(cards_headers));dialogue_cards_resident=false;
}
static pvr_mem_reservation_t kaiba_reservation;
static pvr_txr_surface_t kaiba_surface;
static pvr_poly_hdr_t kaiba_header;
static bool dialogue_kaiba_init(void) {
    const dialogue_asset_t *a=&dialogue_kaiba_asset;
    size_t offset,bytes;
    if(pvr_txr_surface_init(&kaiba_surface,a->width,a->height,PVR_TXR_SURFACE_ARGB1555,PVR_TXR_SURFACE_TWIDDLED,false)<0
       || kaiba_surface.byte_size!=a->bytes
       || pvr_txr_surface_plan_reservation(&kaiba_surface,1,32,&offset,&bytes)<0
       || pvr_mem_reservation_alloc(&kaiba_reservation,bytes)<0
       || pvr_txr_surface_bind_reservation(&kaiba_surface,&kaiba_reservation,offset)<0
       || !load_direct(a->path,a->bytes,a->crc,kaiba_surface.vram))return false;
    texture_header(&kaiba_header,PVR_LIST_TR_POLY,kaiba_surface.vram,pvr_txr_surface_pvr_format(&kaiba_surface),a->width,a->height);
    dialogue_kaiba_resident=true;
    printf("DOTR KAIBA READY bytes=%lu free_vram=%lu\n",(unsigned long)bytes,(unsigned long)pvr_mem_available());
    return true;
}
static void dialogue_kaiba_release(void) {
    release_surfaces("kaiba",&kaiba_surface,1,&kaiba_reservation);
    memset(&kaiba_header,0,sizeof(kaiba_header));dialogue_kaiba_resident=false;
}
static void ui_sprite(unsigned index,float x,float y,float width,float height) {
    assert(index<sizeof(dialogue_ui_sprites)/sizeof(*dialogue_ui_sprites));
    const int16_t *uv=dialogue_ui_sprites[index];assert(uv[8]<=1);
    const pvr_poly_hdr_t *header=map_resident?&map_panel_headers[uv[8]]:&dialogue_headers[uv[8]?4:3];
    quad(header,x,y*(480.0f/448),width,height*(480.0f/448),
         (uv[0]+0.5f)/256,(uv[1]+0.5f)/256,(uv[0]+uv[2]+0.5f)/256,(uv[1]+uv[3]+0.5f)/256,0xffffffff);
}
/* These name-entry decorations are FT4s: their UVs include rotation, not
 * the width/height convention of ordinary campaign sprites. */
static void ui_name_label(unsigned index,float x,float y) {
    const int16_t *r=dialogue_name_labels[index],*uv=dialogue_ui_sprites[r[8]];
    const float sy=480.0f/448;float z=layer++;
    pvr_vertex_t v[4] __attribute__((aligned(32)))={0};
    for(unsigned i=0;i<4;++i) {
        v[i].flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
        v[i].x=x+r[i*2];v[i].y=(y+r[i*2+1])*sy;v[i].z=z;
        v[i].u=(uv[i*2]+.5f)/256;v[i].v=(uv[i*2+1]+.5f)/256;v[i].argb=0xffffffff;
    }
    assert(pvr_prim(&dialogue_headers[3],sizeof(dialogue_headers[3]))==0);assert(pvr_prim(v,sizeof(v))==0);
}
static void ui_gradient(float x0,float y0,float x1,float y1,uint32_t top,uint32_t bottom) {
    float z=layer++,scale=480.0f/448;
    pvr_vertex_t v[4] __attribute__((aligned(32)))={
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=y0*scale,.z=z,.argb=top},
        {.flags=PVR_CMD_VERTEX,.x=x1,.y=y0*scale,.z=z,.argb=top},
        {.flags=PVR_CMD_VERTEX,.x=x0,.y=y1*scale,.z=z,.argb=bottom},
        {.flags=PVR_CMD_VERTEX_EOL,.x=x1,.y=y1*scale,.z=z,.argb=bottom}};
    assert(pvr_prim(&solid_header,sizeof(solid_header))==0);assert(pvr_prim(v,sizeof(v))==0);
}
static void ui_window(unsigned kind,float x0,float y0,float x1,float y1,unsigned style,unsigned alpha) {
    assert(kind<11 && kind!=5 && kind!=7);
    if(alpha && style!=3) {
        uint32_t a=(alpha*255/128)<<24;
        uint32_t bright=style==0?0x600000:style==1?0x006060:style==5?0x000060:style==3?0x808080:0;
        uint32_t dark=style==0?0x300000:style==1?0x003030:style==5?0x000030:style==3?0x808080:0;
        float mid=(y0+y1)*0.5f;
        ui_gradient(x0+2,y0+2,x1-2,mid,a|dark,a|bright);
        ui_gradient(x0+2,mid,x1-2,y1-2,a|bright,a|dark);
    }
    const int16_t *indices=dialogue_ui_indices[kind];
    float corner_w=dialogue_ui_sprites[indices[0]][2],corner_h=dialogue_ui_sprites[indices[0]][3];
    for(unsigned i=0;i<8;++i) {
        const int16_t *uv=dialogue_ui_sprites[indices[i]];
        float x=x0,y=y0,w=uv[2],h=uv[3];
        if(i<4) {if(i&1)x=x1-w;if(i&2)y=y1-h;}
        else if(i<6) {x=x0+corner_w;w=x1-x0-2*corner_w;h=corner_h;if(i==5)y=y1-h;}
        else {y=y0+corner_h;h=y1-y0-2*corner_h;w=corner_w;if(i==7)x=x1-w;}
        if(w>0 && h>0)ui_sprite(indices[i],x,y,w,h);
    }
}
static void ui_decor(unsigned index,float dx,float dy) {
    const int16_t *d=dialogue_ui_decor[index],*uv=dialogue_ui_sprites[d[8]];
    if(index==0 || index==4) {ui_sprite(d[8],dx+d[0],dy+d[1],d[2]-d[0],d[5]-d[1]);return;}
    float z=layer++,scale=480.0f/448;
    pvr_vertex_t v[4] __attribute__((aligned(32)))={0};
    for(unsigned i=0;i<4;++i) {
        v[i].flags=i==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX;
        v[i].x=dx+d[i*2];v[i].y=(dy+d[i*2+1])*scale;v[i].z=z;
        v[i].u=(uv[i*2]+0.5f)/256;v[i].v=(uv[i*2+1]+0.5f-(d[9]==2?1:0))/256;v[i].argb=0xffffffff;
    }
    const pvr_poly_hdr_t *header=map_resident?&map_panel_headers[uv[8]]:&dialogue_headers[3];
    assert(pvr_prim(header,sizeof(*header))==0);assert(pvr_prim(v,sizeof(v))==0);
}
static unsigned dialogue_glyph_index(u16 code) {
    code&=0x1fff;
    for(unsigned i=0;i<DIALOGUE_GLYPH_COUNT;++i)if(dialogue_codes[i]==code)return i;
    assert(false);return 0;
}
static void dialogue_glyph(unsigned index,float x,float y,unsigned width,float sx,const float alpha[4],unsigned brightness) {
    unsigned u=index%(DIALOGUE_FONT_WIDTH/24)*24,v=index/(DIALOGUE_FONT_WIDTH/24)*24;
    const pvr_poly_hdr_t *header=dialogue_codes[index]>=MAPLE_BUTTON_CODE_FIRST?&dialogue_maple_header:&dialogue_headers[0];
    if(brightness!=255) {
        uint32_t color=0xff000000|brightness*0x010101;
        quad(header,x,y*(480.0f/448),width*sx,22*(480.0f/448),u/(float)DIALOGUE_FONT_WIDTH,v/(float)DIALOGUE_FONT_HEIGHT,
             (u+width)/(float)DIALOGUE_FONT_WIDTH,(v+22)/(float)DIALOGUE_FONT_HEIGHT,color);return;
    }
    gradient_quad(header,x,y,width*sx,22,u/(float)DIALOGUE_FONT_WIDTH,v/(float)DIALOGUE_FONT_HEIGHT,
                  (u+width)/(float)DIALOGUE_FONT_WIDTH,(v+22)/(float)DIALOGUE_FONT_HEIGHT,alpha);
}
static void dialogue_window_text(const char *text,float x,float y,unsigned font) {
    const unsigned widths[]={16,9,22};assert(font<3);
    const pvr_poly_hdr_t *header=map_resident?&map_panel_headers[1]:&dialogue_headers[4];
    for(;*text;++text) {
        int c=(unsigned char)*text;int glyph=c>='A'&&c<='Z'?c-'A':c>='0'&&c<='9'?26+c-'0':c=='?'?36:-1;
        if(glyph<0) {x+=font==2?11:widths[font];continue;}
        const duel_ui_slice_t *s=&duel_ui_fonts[37*font+glyph];float w=s->u1-s->u0,h=s->v1-s->v0;
        quad(header,x+(font==2?0:(widths[font]-w)*.5f),y*(480.0f/448),w,h*(480.0f/448),(s->u0+.5f)/256,(s->v0+.5f)/256,(s->u1+.5f)/256,(s->v1+.5f)/256,0xffffffff);
        x+=font==2?w:widths[font];
    }
}
static void dialogue_name_glyph(u16 code,float x,float y,uint32_t color) {
    unsigned index=dialogue_glyph_index(code),u=index%(DIALOGUE_FONT_WIDTH/24)*24,v=index/(DIALOGUE_FONT_WIDTH/24)*24;
    quad((code&0x1fff)>=MAPLE_BUTTON_CODE_FIRST?&dialogue_maple_header:&dialogue_headers[0],x,y*(480.0f/448),22,22*(480.0f/448),u/(float)DIALOGUE_FONT_WIDTH,v/(float)DIALOGUE_FONT_HEIGHT,(u+22)/(float)DIALOGUE_FONT_WIDTH,(v+22)/(float)DIALOGUE_FONT_HEIGHT,color);
}
static unsigned dialogue_name_width(void) {
    unsigned width=0;const dialogue_state_t *w=dialogue_state();
    for(unsigned i=0;i<w->length;++i)width+=(w->name[i]&0x2000)?12:22;
    return width;
}
static void dialogue_message_tinted(unsigned index,float x,float y,bool fading,float maximum_width,unsigned brightness) {
    const dialogue_message_t *m=&dialogue_messages[index];const dialogue_state_t *w=dialogue_state();
    unsigned widths[3]={0},name_width=dialogue_name_width();
    for(unsigned i=0;i<m->count;++i) {
        const dialogue_glyph_t *g=&dialogue_glyphs[m->start+i];
        widths[g->y/22]+=g->glyph==65535?name_width:g->glyph==65534?(w->length?((w->name[0]&0x2000)?12:22):0):g->width;
    }
    unsigned width=1;for(unsigned line=0;line<3;++line)if(widths[line]>width)width=widths[line];
    float sx=width>maximum_width?maximum_width/width:1;
    unsigned extra[3]={0};
    for(unsigned i=0;i<m->count;++i) {
        const dialogue_glyph_t *g=&dialogue_glyphs[m->start+i];unsigned line=g->y/22;
        bool name_token=g->glyph>=65534;
        unsigned count=g->glyph==65535?w->length:g->glyph==65534?(w->length?1:0):1;
        for(unsigned j=0;j<count;++j) {
            unsigned advance=name_token?((w->name[j]&0x2000)?12:22):g->width;
            unsigned glyph=name_token?dialogue_glyph_index(w->name[j]):g->glyph;
            float gx=g->x+extra[line],a[4]={128,128,128,128};
            if(fading) {
                const s16 *v=w->unk5380[line+1];
                a[0]=text_alpha(v,gx/width,0);a[1]=text_alpha(v,(gx+advance)/width,0);
                a[2]=text_alpha(v,gx/width,1);a[3]=text_alpha(v,(gx+advance)/width,1);
            }
            dialogue_glyph(glyph,x+gx*sx,y+g->y,advance,sx,a,brightness);
            if(name_token)extra[line]+=advance;
        }
    }
}
static void dialogue_message(unsigned index,float x,float y,bool fading,float maximum_width) {
    dialogue_message_tinted(index,x,y,fading,maximum_width,255);
}
static void dialogue_label_glyph(unsigned glyph,unsigned advance,float x,float y,float sx,float height) {
    float u=glyph%(DIALOGUE_FONT_WIDTH/24)*24,v=glyph/(DIALOGUE_FONT_WIDTH/24)*24;
    quad(&dialogue_headers[0],x,y*(480.0f/448),advance*sx,height*(480.0f/448),
         u/DIALOGUE_FONT_WIDTH,v/DIALOGUE_FONT_HEIGHT,
         (u+advance)/DIALOGUE_FONT_WIDTH,(v+22)/DIALOGUE_FONT_HEIGHT,0xffffffff);
}
static void dialogue_name_label(unsigned stage,float x,float y,float maximum,float height) {
    assert(stage>=1&&stage<=21);
    const dialogue_message_t *m=&dialogue_messages[DIALOGUE_DUELIST_NAME_INDEX+stage-1];
    float sx=shz_fminf(height/22,maximum/m->width);
    for(unsigned i=0;i<m->count;++i) {
        const dialogue_glyph_t *g=&dialogue_glyphs[m->start+i];
        dialogue_label_glyph(g->glyph,g->width,x+g->x*sx,y,sx,height);
    }
}
static void dialogue_profile_label(float x,float y,float maximum,float height) {
    unsigned width=0,count=0;
    for(;count<12;) {
        u16 code=StringBlob[2+count++];
        if(code&0x1fff)width+=code&0x2000?12:22;
        if(code&0x8000)break;
    }
    if(!width)return;
    float sx=shz_fminf(height/22,maximum/width);
    for(unsigned i=0;i<count;++i) {
        u16 code=StringBlob[i+2];
        if(!(code&0x1fff))continue;
        unsigned advance=code&0x2000?12:22;
        dialogue_label_glyph(dialogue_glyph_index(code),advance,x,y,sx,height);
        x+=advance*sx;
    }
}
static void dialogue_speaker_draw(void) {
    const dialogue_state_t *w=dialogue_state();if(!w->duelistSlide[1])return;
    float slide_x=640-w->duelistSlide[1]*640/1024.0f,slide_y=256-w->duelistSlide[1]*256/1024.0f;
    const int16_t *name=dialogue_ui_windows[0],*face=dialogue_ui_windows[1];
    ui_decor(0,slide_x+144,304);
    ui_window(name[4],name[0]+slide_x+144,name[1]+304,name[2]+slide_x+144,name[3]+304,0,128);
    const float alpha[]={128,128,128,128};unsigned blink=w->frame%120,frame=blink<116?1:blink<118?2:3;
    for(unsigned part=0;part<2;++part) {
        const dialogue_face_frame_t *f=&dialogue_face_frames[part?frame:0];
        gradient_quad(&dialogue_headers[1],face[0]-480+f->x,face[1]+320+slide_y+f->y,f->right-f->left,f->bottom-f->top,
                      f->left/256.0f,f->top/256.0f,f->right/256.0f,f->bottom/256.0f,alpha);
    }
    ui_window(face[4],face[0]-480,face[1]+320+slide_y,face[2]-480,face[3]+320+slide_y,0,0);
    ui_decor(1,-480,slide_y+184);ui_decor(2,-480,slide_y+184);ui_decor(3,-480,slide_y+176);
    dialogue_message(DIALOGUE_SPEAKER_INDEX,197+slide_x,325,false,324);
}
static void dialogue_kaiba_draw(void) {
    const dialogue_state_t *w=dialogue_state();if(!w->duelistSlide[0])return;
    assert(dialogue_kaiba_resident);
    float slide_x=w->duelistSlide[0]*640/1024.0f-640,slide_y=w->duelistSlide[0]*256/1024.0f-256;
    const int16_t *name=dialogue_ui_windows[0],*face=dialogue_ui_windows[1];
    ui_decor(4,slide_x,0);
    ui_window(name[4],name[0]+slide_x,name[1],name[2]+slide_x,name[3],1,128);
    const float alpha[]={128,128,128,128};
    unsigned blink=w->frame%120,eye=blink<116?1:blink<118?2:3;
    /* Same source parts; deterministic blink/mouth pacing, no retail RNG. */
    unsigned mouth=4;
    if(w->talkSpeaker==3 && w->talkStep==4)mouth+=(w->frame/5)%3;
    const unsigned frames[]={0,eye,mouth};
    for(unsigned part=0;part<3;++part) {
        const dialogue_face_frame_t *f=&dialogue_kaiba_frames[frames[part]];
        gradient_quad(&kaiba_header,face[0]+f->x,face[1]+slide_y+f->y,f->right-f->left,f->bottom-f->top,
                      f->left/256.0f,f->top/256.0f,f->right/256.0f,f->bottom/256.0f,alpha);
    }
    ui_window(face[4],face[0],face[1]+slide_y,face[2],face[3]+slide_y,1,0);
    ui_decor(5,0,slide_y);ui_decor(6,0,slide_y);ui_decor(7,0,slide_y);
    dialogue_message(DIALOGUE_KAIBA_NAME_INDEX,53+slide_x,21,false,324);
}
/* Source deck selection: three 120x180 cards, front card drawn last.
 * Full faces are baked once; selection never composes text on the target. */
static void dialogue_deck_draw(void) {
    const dialogue_state_t *w=dialogue_state();const float sy=480.0f/448;
    unsigned cur=w->deck_phase==0?(w->deck_done?w->deck_done:2):w->choice;
    unsigned deck=w->deck_choices[cur],value=dialogue_deck_average[deck];
    float right=640-(int)(w->window_open*640/100),left=-right;
    ui_window(2,27,171,43+570*w->window_open/100.0f,187+122*w->window_open/100.0f,2,64);
    ui_window(9,474+right,267,604+right,301,3,64);
    dialogue_name_glyph(MAPLE_BUTTON_CODE_LAST,501+right,276,0xffffffff);
    dialogue_window_text("ENTER",534+right,273,1);
    ui_window(1,10+left,139,250+left,171,2,64);
    dialogue_message(DIALOGUE_DECK_TITLE_INDEX,16+left,145,false,240);
    dialogue_window_text("THE AVERAGE",46+left,230,1);
    dialogue_window_text("SUMMON LEVEL",82+left,245,1);
    dialogue_window_text("THE MAIN ATTRIBUTES",418+right,181,1);
    dialogue_window_text("THE MAIN RACES",418+right,221,1);
    for(unsigned n=0;n<value/100;++n)ui_sprite(146,50+16*n+left,274,16,16);
    unsigned partial=(value%100)*16/100;
    if(partial) {
        const int16_t *uv=dialogue_ui_sprites[169];
        quad(&dialogue_headers[4],50+16*(value/100)+left,274*sy,partial,16*sy,
             (uv[0]+.5f)/256,(uv[1]+.5f)/256,(uv[0]+partial+.5f)/256,(uv[1]+uv[3]+.5f)/256,0xffffffff);
    }
    unsigned digits[]={value/100%10,10,value/10%10,value%10};
    for(unsigned i=0;i<4;++i)dialogue_name_glyph(dialogue_deck_number_codes[digits[i]],160+16*i+left,272,0xffffffff);
    const unsigned attrs[]={0,138,143,140,141,139,142};
    const unsigned types[]={0,78,88,93,79,83,85,86,87,81,82,89,84,90,91,92,80,94,95,96,97,101};
    unsigned name_icon=0;
    for(unsigned i=0;i<4;++i) {
        unsigned attr=(dialogue_deck_attributes[deck]>>(3*i))&7;
        unsigned type=(dialogue_deck_types[deck]>>(5*i))&31;
        if(attr&&attr<sizeof(attrs)/sizeof(*attrs))ui_sprite(attrs[attr],520-32*i+right,196,24,24);
        if(type&&type<sizeof(types)/sizeof(*types)) {
            ui_sprite(types[type],520-32*i+right,235,24,24);name_icon=types[type];
        }
    }
    ui_window(9,34+left,178,247+left,212,1,64);
    if(name_icon)ui_sprite(name_icon,39+left,183,24,24);
    dialogue_message(DIALOGUE_CARD_NAME_INDEX+deck,69+left,183,false,170);
    if(w->deck_phase>=4)return;
    for(unsigned i=0;i<3;++i) {
        unsigned slot=(w->choice+2-i)%3;int offset=36-18*(int)i;
        unsigned slide=w->turn_ticks*20;
        if(w->turn==1) {
            slot=(w->choice+3-i)%3;
            offset=i==0?(int)(slide*36/100):i==1?36-(int)(slide*18/100):18-(int)(slide*18/100);
        } else if(w->turn==2)offset=i==0?36-(int)(slide*36/100):i==1?18+(int)(slide*18/100):(int)(slide*18/100);
        float x=310+offset+(w->deck_slide[i]*640/100-640);
        quad(&cards_headers[slot],x-60,(224+(10-90)*.94f)*sy,120,180*.94f*sy,0,0,1,368.0f/512,0xffffffff);
    }    for(unsigned i=0;i<2;++i)if(!w->turn||w->turn==(i?2:1)) {
        /* Arrow descriptor is an FT4, with absolute UV corners. */
        const int16_t *uv=dialogue_ui_sprites[147];
        float x=(i?372+right:224+left);
        quad(&dialogue_headers[3],x,241*sy,24,24*sy,
             (uv[i?2:0]+.5f)/256,(uv[1]+.5f)/256,(uv[i?0:2]+.5f)/256,(uv[5]+.5f)/256,0xffffffff);
    }

}
static void dialogue_draw(void) {
    if(!dialogue_resident || !dialogue_ui_palette_resident)return;
    const dialogue_state_t *w=dialogue_state();const float scale=480.0f/448;
    if(w->phase==DIALOGUE_TALK || w->phase==DIALOGUE_PRACTICE || w->phase==DIALOGUE_PRACTICE_PENDING || w->phase==DIALOGUE_DECK || w->phase==DIALOGUE_FACTION) {
        dialogue_speaker_draw();dialogue_kaiba_draw();
    }
    if(w->phase==DIALOGUE_TALK) {
        bool upper=w->talkSpeaker==3;
        dialogue_message(dialogue_message_index(),upper?24:160,upper?48:352,true,464);
        if(w->talkStep==4)
            dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,upper?486:602,upper?103:414,maple_confirm_pulse(w->frame));
    }
    else if(w->phase==DIALOGUE_PRACTICE) {
        unsigned open=w->window_open;float slide=(100-open)*6.4f;
        ui_window(2,91,147,107+442*open/100.0f,163+138*open/100.0f,2,64);
        /* Original lower-right confirm frame, with native controller wording. */
        ui_window(9,410+slide,259,540+slide,293,3,64);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_LAST,426+slide,264,0xffffffff);
        dialogue_window_text("ENTER",454+slide,270,1);
        if(open==100&&!w->window_closing) {
            ui_window(8,151,176+48*w->choice,479,209+48*w->choice,3,64);
            for(unsigned i=0;i<2;++i)dialogue_message_tinted(DIALOGUE_PRACTICE_INDEX+i,159,180+48*i,false,320,i==w->choice?255:128);
        }
    } else if(w->phase==DIALOGUE_FACTION) {
        ui_window(2,91,147,549,301,2,64);
        ui_window(8,176,176+48*w->choice,496,209+48*w->choice,3,64);
        /* Original white/red roses and the two original allegiance labels. */
        const int16_t *white=dialogue_ui_decor[4],*red=dialogue_ui_decor[0];
        ui_sprite(white[8],144,176,32,32);ui_sprite(red[8],144,224,32,32);
        for(unsigned i=0;i<2;++i)
            dialogue_message_tinted(DIALOGUE_FACTION_INDEX+i,184,180+48*i,false,312,i==w->choice?255:128);
        ui_window(9,410,259,540,293,3,64);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_LAST,426,264,0xffffffff);
        dialogue_window_text("ENTER",454,270,1);
    } else if(w->phase==DIALOGUE_PRACTICE_PENDING) {
        /* Keep the campaign scene behind the source mode-change fade. */
    } else if(w->phase==DIALOGUE_DECK) {
        assert(dialogue_cards_resident);
        dialogue_deck_draw();
    } else if(w->phase==DIALOGUE_NAME || w->phase==DIALOGUE_OPEN_NAME || w->phase==DIALOGUE_CLOSE_NAME) {
        /* Source 6-percent opening and alternating-row horizontal slides. */
        if(!w->window_open)return;
        float left=(100-w->window_open)*6.4f,right=-left;
        ui_window(2,-64,16,704,32+404*w->window_open/100.0f,2,64);
        ui_window(2,28+left,28,264+left,60,5,128);dialogue_window_text("NAME ENTRY",71+left,35,2);
        ui_window(0,176+right,88,464+right,128,2,64);
        for(unsigned i=0;i<3;++i) {
            float lx=i==0?272:i==1?164:464,ly=i==0?74:92;
            ui_name_label(i,lx+right,ly);
        }
        for(unsigned i=0;i<w->length;++i) {
            dialogue_name_glyph(w->name[i],190+i*22+right,96,0xff000000);
            dialogue_name_glyph(w->name[i],188+i*22+right,94,0xffffffff);
        }
        if(w->length<12) {
            unsigned pulse=w->frame%16*16;pulse=pulse>128?256-pulse:pulse;
            rect(185+w->length*22+right,94*scale,28,28*scale,((pulse*255/128)<<24)|0x000080);
        }
        for(unsigned row=0;row<6;++row)for(unsigned col=0;col<15;++col) {
            float x=80+32*col+(row&1?left:right),y=148+36*row;
            unsigned band=w->table==0?0:w->table==1?3:6;
            const int16_t *rgb=dialogue_name_colors[band+col/5+(row&1)];
            uint32_t color=0xff000000;for(unsigned k=0;k<3;++k) {unsigned c=((unsigned)rgb[k]/2*3)*255/128;if(c>255)c=255;color|=c<<(16-8*k);}
            const int16_t *uv=dialogue_ui_sprites[DIALOGUE_NAME_TILE];
            quad(&dialogue_headers[3],x,y*scale,28,28*scale,(uv[0]+.5f)/256,(uv[1]+.5f)/256,(uv[0]+uv[2]+.5f)/256,(uv[1]+uv[3]+.5f)/256,color);
            u16 code=dialogue_grid_display[w->table][row*15+col];
            dialogue_name_glyph(code,x+5,y+5,0xff000000);dialogue_name_glyph(code,x+3,y+3,0xffffffff);
        }
        ui_window(10,76+w->column*32+left,144+w->row*36,112+w->column*32+left,180+w->row*36,3,0);
        if(w->typing) {
            float t=(5-w->typing)/5.0f,x=83+(w->picked_cell%15)*32,y=151+(w->picked_cell/15)*36;
            x+=(188+w->length*22-x)*t;y+=(94-y)*t;
            dialogue_name_glyph(dialogue_grid_display[w->picked_table][w->picked_cell],x+2,y+2,0xff000000);
            dialogue_name_glyph(dialogue_grid_display[w->picked_table][w->picked_cell],x,y,0xffffffff);
        }
        ui_window(9,48+left,383,588+left,417,3,64);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST,142+left,390,0xffffffff);
        dialogue_window_text("SELECT",166+left,394,1);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST+1,228+left,390,0xffffffff);
        dialogue_window_text("DELETE",252+left,394,1);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST+2,314+left,390,0xffffffff);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_FIRST+3,338+left,390,0xffffffff);
        dialogue_window_text("PAGE",362+left,394,1);
        dialogue_name_glyph(MAPLE_BUTTON_CODE_LAST,406+left,390,0xffffffff);
        dialogue_window_text("OK",430+left,394,1);
    }
}
static void c401_draw(void) {
    if(!dialogue_resident || !c401_active())return;
    stone_camera_t camera;const campaign_scene_t *s=campaign_scene();
    stone_camera_prepare(&camera,s->camera_mode,s->zoom,s->spin);
    if(s->camera_mode>=2)stone_camera_speaker(&camera,s->zoom,s->camera_mode,dialogue_state()->eventPictureZoom);
    shz_mat4x4_t saved;shz_xmtrx_store_4x4(&saved);shz_xmtrx_load_4x4(&camera.matrix);
    assert(pvr_prim(&dialogue_headers[2],sizeof(dialogue_headers[2]))==0);
    /* All 32 C401 ribbons share the same longitudinal energy profile.
     * Sample it once per simulation tick and preserve the module's alpha,
     * texture coordinates, world positions and flash envelope. */
    static unsigned last_tick;
    static uint32_t ribbon_rgb[33];
    if(!ribbon_rgb[0]||last_tick!=s->frame) {
        sh4der_blade_frame_t energy;
        dotrdc_energy_prepare(&energy,s->frame);
        for(unsigned i=0;i<=32;++i)
            ribbon_rgb[i]=dotrdc_energy_color(&energy,i/32.0f,0xffffff);
        last_tick=s->frame;
    }
    c401_quad_t q;
    for(unsigned i=0;i<1024;++i)if(c401_quad(i,&q)) {
        projected_vertex_t p[4];unsigned inside=0;
        for(unsigned k=0;k<4;++k) {
            shz_vec4_t v=shz_xmtrx_transform_vec4(shz_vec4_init(q.x[k],q.y[k],q.z[k],1));
            uint32_t color=(q.color[k]&0xff000000)|ribbon_rgb[i%32+k/2];
            p[k]=(projected_vertex_t){v.x,v.y,v.z,q.u[k],q.v[k],color};
            if(v.z>=1)++inside;
        }
        if(inside==4)stone_submit(p,4);
        else if(inside) {
            projected_vertex_t a[]={p[0],p[1],p[2]},b[]={p[2],p[1],p[3]};
            clipped_triangle(a);clipped_triangle(b);
        }
    }
    shz_xmtrx_load_4x4(&saved);
}
