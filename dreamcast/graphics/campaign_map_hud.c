#include "campaign_map_hud.h"
#include "ready_texture_read.h"
#ifndef DOTR_SCENE_BANKS
#include "campaign_map_font.inc"
#endif

enum { FIRST_INK = 34 };
extern const uint8_t textAlphas[], textColors[];

static void bind_font(dotr_map_hud_t *hud) {
    const unsigned gain[] = {64,128,255};
    for(unsigned i=0; i<DOTR_MAP_INKS; ++i) {
        pvr_poly_cxt_t c;
        pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,PVR_TXRFMT_PAL4BPP|PVR_TXRFMT_4BPP_PAL(FIRST_INK+i),
                         512,512,hud->atlas.vram,PVR_FILTER_NONE);
        c.gen.culling=PVR_CULLING_NONE;
        c.gen.fog_type=PVR_FOG_DISABLE;
        c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
        c.depth.write=PVR_DEPTHWRITE_DISABLE;
        /* Labels use white vertices. Dialogue additionally modulates
         * the same ink with four independent game-owned fade weights. */
        c.txr.env=PVR_TXRENV_MODULATEALPHA;
        pvr_poly_compile(&hud->font.ink[i],&c);
        for(unsigned j=0; j<16; ++j) {
            unsigned gray=(textColors[j]*gain[i])>>7;
            if(gray>255) gray=255;
            unsigned alpha=(textAlphas[j]*255u+64u)>>7;
            hud->font.colors[i][j]=(alpha<<24)|gray*0x10101;
        }
    }
}

int dotr_map_hud_poll(dotr_map_hud_t *h,uint32_t medium,dotr_model_verify_t verify) {
    if(!h || !medium || !verify || h->closing) return -EINVAL;
    if(h->fault) return h->fault;
    if(h->windows.medium && h->windows.medium!=medium) return -ESTALE;
    if(h->ready) return 0;
    int rc=0;
    /* Options and quit use the deck font with the existing panel digit CLUT. */
    if(!h->windows.medium) rc=dotr_duel_window_media_begin_deck(&h->windows,medium);
#ifdef DOTR_SCENE_BANKS
    if(!rc && !h->atlas.vram)
        rc=dotr_duel_window_media_poll(&h->windows,medium,verify);
    if(!rc)
        rc=dotr_scene_bank_step(&h->writer,&dotr_bank_map_font,&h->atlas,1,NULL,0);
    if(!rc) {
        bind_font(h);
        h->ready=true;
    }
#else
    if(!rc && !h->atlas.vram) {
        rc=dotr_duel_window_media_poll(&h->windows,medium,verify);
        if(!rc && pvr_txr_surface_alloc(&h->atlas,512,512,PVR_TXR_SURFACE_PAL4BPP,
                                       PVR_TXR_SURFACE_TWIDDLED,false)<0)
            rc=errno ? -errno : -ENOMEM;
    }
    if(!rc) {
        const dotr_model_extent_t *range=&map_font_ranges[h->chunk];
        const size_t count=sizeof(map_font_ranges)/sizeof(*map_font_ranges);
        rc=dotr_ready_texture_band(&h->read,"/cd/UI/MAPFONT.PVR",131072,range,&h->atlas,
                                   range->offset,h->chunk+1<count ? range+1 : NULL);
        if(!rc) {
            if(++h->chunk < count) return -EAGAIN;
            bind_font(h);
            h->ready=true;
        }
    }
#endif
    if(rc && rc!=-EAGAIN) h->fault=rc;
    return rc;
}

static int quad(void *user,const dotr_campaign_ui_quad_t *q) {
    dotr_map_panel_t *p=user;
    return dotr_campaign_map_quad_append(&p->writer,q);
}

static int width(void *user,int id) {
    dotr_map_panel_t *p=user;
    return dotr_map_measure(&p->owner->layout,id);
}

static int text(void *user,const dotr_map_text_t *item) {
    dotr_map_panel_t *p=user;
    return dotr_map_text_append(&p->owner->layout,&p->owner->font,p->view.materials,item,p->writer.ordered);
}

static int button(void *user,unsigned key,int x,int y) {
    dotr_map_panel_t *p=user;
    dotr_field_packet_buffer_t *s=p->writer.ordered;
    return dotr_maple_glyph_append(p->view.materials,key,x,y,s->packets,s->capacity,&s->bytes);
}

int dotr_map_hud_capture(dotr_map_hud_t *h,uint32_t medium,dotr_map_panel_t *p,
                         dotr_field_packet_buffer_t *s,dotr_campaign_map_ui_t *ui) {
    if(!h || !p || !s || !ui || !s->packets || s->bytes || ((uintptr_t)s->packets&31)) return -EINVAL;
    if(!h->ready || h->closing || p->owner) return -EBUSY;
    int rc=dotr_duel_window_media_acquire_panels(&h->windows,medium,&p->view);
    if(rc) return rc;
    p->owner=h;
    rc=dotr_campaign_window_bind(&p->materials,&p->view.windows);
    if(rc) return rc; /* caller retires failed captures too */
    p->writer=(dotr_map_quad_writer_t){.materials=&p->materials,.ordered=s};
    h->layout.measured=-1;
    ui->quads=(dotr_campaign_ui_sink_t){quad,p};
    ui->width=width;
    ui->text=text;
    ui->button=button;
    return 0;
}

int dotr_map_hud_activate(dotr_map_panel_t *p,bool retained) {
    if(!p || !p->owner) return -EINVAL;
    dotr_map_hud_t *h=p->owner;
    if(!retained) {
        h->windows.assets.active=h->windows.panel_palettes_active=h->active=false;
    }
    int rc=dotr_duel_window_media_activate_panels(&h->windows,&p->view);
    if(rc || h->active) return rc;
    if(pvr_set_pal_entries(FIRST_INK*16,&h->font.colors[0][0],16*DOTR_MAP_INKS)<0)
        return errno ? -errno : -EIO;
    h->active=true;
    return 0;
}

int dotr_map_hud_release(dotr_map_panel_t *p) {
    if(!p || !p->owner) return 0;
    int rc=dotr_duel_windows_release(&p->owner->windows.assets,p->view.windows.generation);
    if(!rc) *p=(dotr_map_panel_t){0};
    return rc;
}

int dotr_map_hud_close(dotr_map_hud_t *h) {
    if(!h) return -EINVAL;
    h->closing=true;
    int rc=dotr_ready_texture_drain(&h->read);
#ifdef DOTR_SCENE_BANKS
    if(!rc) rc=dotr_scene_bank_drain(&h->writer);
#endif
    if(!rc && h->windows.medium) rc=dotr_duel_window_media_close(&h->windows);
    if(rc) return rc;
    if(h->atlas.vram) pvr_txr_surface_release(&h->atlas);
    *h=(dotr_map_hud_t){0};
    return 0;
}
