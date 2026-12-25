#include "gallery_bank.h"
#include "native_pvr.h"
#include <stddef.h>
#include <errno.h>
#include <string.h>

enum { ROW_W=304, ROW_H=54, STRIDE=(ROW_W+31)&~31, U_SIZE=512 };
enum { FREE, UNCERTAIN, WRITING, COMPLETE };

static int device_error(void) { return errno ? -errno : -EIO; }

/* An error from a list does not mean the writer is done. Even discarded
 * images stay pinned until their own valid ticket reaches COMPLETE. */
static int settle(dotr_gallery_page_t *page) {
    if(page->state==COMPLETE) return 0;
    if(page->state!=WRITING) return -EIO;
    pvr_render_stage_t stage;
    if(pvr_render_ticket_get_stage(&page->ticket,&stage)<0) return device_error();
    if(stage<PVR_RENDER_STAGE_COMPLETE) return -EAGAIN;
    page->state=COMPLETE;
    return 0;
}

static bool visible_ghost(const dotr_deck_ghost_t *g) {
    return g->opacity && g->x>-ROW_W && g->x<640 && g->y>-ROW_H && g->y<448;
}

/* Coordinates and alpha change on every draw. Reuse only complete flattened
 * rows whose actual text, counts, leader state and window owner still match. */
static unsigned find_tile(const dotr_gallery_page_t *p, const dotr_deck_card_t *card) {
    for(unsigned i=0;i<p->count;++i)
        if(!memcmp(&p->cards[i],card,offsetof(dotr_deck_card_t,dim)+sizeof(card->dim)))
            return i;
    return p->count;
}

static bool reuse(dotr_gallery_page_t *p, dotr_gallery_bank_t *b) {
    const dotr_deck_frame_t *f=&b->view.deck;
    if(p->state!=COMPLETE || p->failure || p->owner!=b->owner || p->deck!=f->deck)
        return false;
    for(unsigned i=0;i<f->ghost_count;++i) {
        if(!visible_ghost(&f->ghosts[i])) continue;
        unsigned tile=find_tile(p,&f->ghosts[i].card);
        if(tile==p->count) return false;
        b->tile[i]=tile;
    }
    ++p->refs;
    b->page=p;
    return true;
}

static int render_rows(dotr_gallery_bank_t *b, dotr_gallery_page_t *p, void *scratch,
                       size_t capacity, const uint8_t *source) {
    const dotr_deck_frame_t *f=&b->view.deck;
    const unsigned height=ROW_H*p->count;
    unsigned rows=64;
    while(rows<height) rows*=2;
    if(pvr_check_ready()<0) return -EAGAIN;
    if(pvr_wait_ready()<0) return device_error();
    int rc=dotr_gallery_bank_activate(b);
    if(rc) return rc;
    if(pvr_txr_surface_alloc(&p->target,STRIDE,rows,PVR_TXR_SURFACE_RGB565,
                             PVR_TXR_SURFACE_STRIDE,false)<0) return device_error();
    pvr_poly_cxt_t c;
    pvr_poly_cxt_txr(&c,PVR_LIST_TR_POLY,
                     PVR_TXRFMT_RGB565|PVR_TXRFMT_NONTWIDDLED|PVR_TXRFMT_X32_STRIDE,
                     U_SIZE,rows,p->target.vram,PVR_FILTER_NONE);
    c.gen.culling=PVR_CULLING_NONE;
    c.gen.fog_type=PVR_FOG_DISABLE;
    c.depth.write=PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison=PVR_DEPTHCMP_GEQUAL;
    c.txr.env=PVR_TXRENV_MODULATEALPHA;
    c.txr.uv_clamp=PVR_UVCLAMP_UV;
    c.blend.src=PVR_BLEND_SRCALPHA;
    c.blend.dst=PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&p->header,&c);
    dotr_pvr_prepare_ordered();
    if(pvr_scene_begin_rtt(p->target.vram,ROW_W,height,STRIDE)<0) {
        rc=device_error();
        pvr_txr_surface_release(&p->target);
        return rc;
    }
    p->owner=b->owner;
    p->deck=f->deck;
    p->refs=1;
    p->state=UNCERTAIN;
    b->page=p;
    /* An entry without card data draws just its frame over clear black. */
    const pvr_background_plane_t bg={.depth=0.00001f,
        .vertices={{0,0,0.00001f,0},{2*ROW_W,0,0.00001f,0},{0,2*(int)height,0.00001f,0}}};
    if(pvr_scene_set_background_plane(&bg)<0) rc=device_error();
    if(dotr_pvr_enter_ordered_pass()<0) return device_error();
    if(!rc && pvr_list_begin(PVR_LIST_TR_POLY)<0) rc=device_error();
    else if(!rc) {
        for(unsigned i=0;!rc && i<p->count;++i) {
            dotr_field_packet_buffer_t row={scratch,capacity,0};
            rc=dotr_deck_ghost_row(&b->colors,&b->media.materials->icons,&b->text,
                                   f,source[i],i,&row);
            if(!rc && pvr_prim(scratch,row.bytes)<0) rc=device_error();
        }
        if(pvr_list_finish()<0 && !rc) rc=device_error();
    }
    if(pvr_scene_finish_tracked(&p->ticket)<0) return device_error();
    const pvr_render_ticket_t *t=&p->ticket;
    if(!t->id || !t->to_texture || t->target!=p->target.vram || t->width!=ROW_W ||
       t->height!=height || t->stride!=STRIDE) return -EIO;
    p->state=WRITING;
    p->failure=rc;
    return -EAGAIN;
}

int dotr_gallery_bank_prepare_ghosts(dotr_gallery_bank_t *b, dotr_gallery_flight_cache_t *cache,
                                     void *scratch, size_t capacity) {
    if(!b || b->mode!=6 || !b->owner || !cache) return -EINVAL;
    if(b->page) {
        int rc=settle(b->page);
        return rc ? rc : b->page->failure;
    }
    const dotr_deck_frame_t *f=&b->view.deck;
    if(f->ghost_count>DOTR_DECK_GHOSTS) return -ERANGE;
    unsigned visible=0;
    for(unsigned i=0;i<f->ghost_count;++i) {
        const dotr_deck_ghost_t *g=&f->ghosts[i];
        if(g->opacity>128) return -ERANGE;
        if(visible_ghost(g)) ++visible;
    }
    if(!visible) return 0;
    dotr_gallery_page_t *p=NULL;
    for(unsigned i=0;i<DOTR_DUEL_WINDOWS_FRAMES;++i) {
        if(reuse(&cache->pages[i],b)) return 0;
        if(cache->pages[i].state==FREE) p=&cache->pages[i];
    }
    if(!p) return -ENOSPC;
    if(!scratch || ((uintptr_t)scratch&31u)) return -EINVAL;
    if(capacity<DOTR_GALLERY_FLIGHT_ROW_BYTES) return -ENOSPC;
    uint8_t source[DOTR_DECK_GHOSTS];
    p->count=0;
    for(unsigned i=0;i<f->ghost_count;++i) {
        const dotr_deck_ghost_t *g=&f->ghosts[i];
        if(!visible_ghost(g)) continue;
        unsigned tile=find_tile(p,&g->card);
        if(tile==p->count) {
            source[tile]=i;
            p->cards[tile]=g->card;
            ++p->count;
        }
        b->tile[i]=tile;
    }
    return render_rows(b,p,scratch,capacity,source);
}

int dotr_gallery_bank_ghosts(const dotr_gallery_bank_t *b, dotr_field_packet_buffer_t *ui) {
    if(!b || b->mode!=6 || !b->owner || !ui || !ui->packets || ui->bytes>ui->capacity ||
       (((uintptr_t)ui->packets|ui->bytes)&31u)) return -EINVAL;
    const dotr_deck_frame_t *f=&b->view.deck;
    const dotr_gallery_page_t *p=b->page;
    if(f->ghost_count>DOTR_DECK_GHOSTS) return -ERANGE;
    size_t used=ui->bytes;
    uint8_t *out=ui->packets;
    for(unsigned i=0;i<f->ghost_count;++i) {
        const dotr_deck_ghost_t *g=&f->ghosts[i];
        if(!visible_ghost(g)) continue;
        if(!p || p->state!=COMPLETE) return -EAGAIN;
        if(p->failure) return p->failure;
        if(used==ui->bytes) {
            if(ui->capacity-used<sizeof(p->header)) return -ENOSPC;
            memcpy(out+used,&p->header,sizeof(p->header));
            used+=sizeof(p->header);
        }
        if(ui->capacity-used<4*sizeof(pvr_vertex_t)) return -ENOSPC;
        pvr_vertex_t *v=(pvr_vertex_t *)(out+used);
        const uint32_t tint=(((g->opacity*255u+64u)>>7)<<24)|0xffffffu;
        for(unsigned j=0;j<4;++j) {
            int x=g->x+(j&1 ? ROW_W : 0), y=g->y+(j&2 ? ROW_H : 0);
            x=x<0 ? 0 : x>640 ? 640 : x;
            y=y<0 ? 0 : y>448 ? 448 : y;
            v[j]=(pvr_vertex_t){
                .flags=j==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
                .x=x,.y=y+16,.z=(int)(f->depth+1u)*0x1p-24f,
                .u=(x-g->x)*(1.0f/U_SIZE),.v=(b->tile[i]*ROW_H+y-g->y)/(float)(int)p->target.height,
                .argb=tint,
            };
        }
        used+=4*sizeof(*v);
    }
    ui->bytes=used;
    return 0;
}

static int check_inks(const dotr_duel_window_media_t *owner, unsigned first) {
    if(!owner->with_banner_font)
        return -ENOENT;
    /* A gallery uses the two window banks and the ordinary HUD sub-banks.
     * Do not borrow a battle owner's effect reservations. */
    if(first > 64-DOTR_DECK_INKS || owner->with_bases || owner->with_effects ||
       owner->with_curse || owner->with_numerals || owner->with_sparks ||
       owner->with_glow || owner->with_activation || owner->with_hit || owner->with_bolts)
        return -EINVAL;
    for(unsigned i=first;i<first+DOTR_DECK_INKS;++i)
        if(i/16==owner->assets.bank || i/16==owner->assets.bank+1 ||
           i==owner->digit_bank || i==owner->button_bank)
            return -EINVAL;
    return 0;
}

int dotr_gallery_bank_retire(dotr_gallery_bank_t *bank) {
    if(!bank || !bank->owner) return -EINVAL;
    dotr_gallery_page_t *page=bank->page;
    if(page) {
        int rc=settle(page);
        if(rc) return rc;
    }
    if(bank->art.frame) {
        if(dotr_picture_discard(bank->art.frame)<0) return device_error();
        bank->art=(dotr_deck_art_t){0};
    }
    int status=dotr_duel_windows_release(&bank->owner->assets,bank->media.windows.generation);
    if(!status && page && !--page->refs) {
        pvr_txr_surface_release(&page->target);
        *page=(dotr_gallery_page_t){0};
    }
    if(!status) memset(bank,0,sizeof(*bank));
    return status;
}

static int capture_bank(dotr_gallery_bank_t *bank, unsigned mode,
                        dotr_duel_window_media_t *owner, uint32_t medium,
                        unsigned first_ink,bool indexed) {
    if(!bank || !owner || !medium || (mode!=6 && mode!=8 && mode!=9 && mode!=13 && mode!=15)) return -EINVAL;
    if(bank->owner) return -EBUSY;
    if(mode!=6 && !owner->deck_font) return -ENOENT;
    int status=check_inks(owner,first_ink);
    if(status) return status;
    status=dotr_duel_window_media_acquire_panels(owner,medium,&bank->media);
    if(status) return status;
    bank->owner=owner;
    status=dotr_deck_text_bind(&bank->text,&owner->banner_font,first_ink);
    if(!status) {
        if(mode==8) {
            dotr_deck_materials(&bank->colors);
            status=dotr_trade_capture(&bank->view.trade);
            if(!status) status=dotr_trade_cards(&bank->view.trade,bank->view.panes);
        } else if(mode==9) {
            status=dotr_custom_capture(&bank->view.custom);
        } else if(!status && mode==13) {
            status=dotr_editor_capture(&bank->view.editor);
        } else if(mode==6) {
            dotr_deck_materials(&bank->colors);
            status=dotr_deck_capture_panels(&bank->view.deck,
                                            indexed ? NULL : bank->media.materials->portrait_rows);
        }
    }
    if(status) {
        int release=dotr_gallery_bank_retire(bank);
        return release ? release : status;
    }
    bank->mode=mode;
    return 0;
}

int dotr_gallery_bank_capture(dotr_gallery_bank_t *bank,unsigned mode,
                              dotr_duel_window_media_t *owner,uint32_t medium,unsigned first_ink) {
    return capture_bank(bank,mode,owner,medium,first_ink,false);
}

int dotr_gallery_bank_freeze_deck(dotr_gallery_bank_t *bank,
                                  dotr_duel_window_media_t *owner,uint32_t medium) {
    if(!owner || !owner->deck_font) return -EINVAL;
    return capture_bank(bank,6,owner,medium,48,true);
}

int dotr_gallery_bank_prepare_art(dotr_gallery_bank_t *bank,const uint32_t *checksums,
                                  dotr_picture_frame_t *cache) {
#ifdef DOTR_TEST_ASSET_HASHES
    if(!checksums) return -EINVAL;
#endif
    if(!bank || (bank->mode!=6 && bank->mode!=8) || !cache) return -EINVAL;
    dotr_deck_art_t *art=&bank->art;
    if(art->frame ? art->frame!=cache : cache->count!=0) return -EBUSY;
    const dotr_deck_frame_t *f=&bank->view.deck;
    for(unsigned i=0;i<(bank->mode==8?2u:4u);++i) {
        const dotr_native_picture_t *p=bank->mode==8 ? &bank->view.panes[i].picture :
                                       i ? &f->rewards[i-1] : &f->picture;
        if(!p->extent || p->left>=640 || p->left+p->extent<=0 || (art->ready&(1u<<i))) continue;
        art->frame=cache;
        int rc=dotr_picture_read(cache,p->row,checksums,&art->pins[i]);
        if(rc) return rc;
        art->ready|=1u<<i;
    }
    return 0;
}

static int layer(const dotr_gallery_bank_t *b,unsigned kind,dotr_field_packet_buffer_t *ui) {
    if(!b->owner->deck_font) return -ENOENT;
    return dotr_deck_layer_append(b->media.materials,&b->text,&b->view.deck,&b->art,kind,
                                  ui->packets,ui->capacity,&ui->bytes);
}

int dotr_gallery_bank_lists(const dotr_gallery_bank_t *bank, dotr_field_packet_buffer_t *ui) {
    if(!bank || bank->mode!=6 || !ui) return -EINVAL;
    const dotr_deck_frame_t *frame=&bank->view.deck;
    dotr_field_packet_buffer_t next=*ui;
    int status=dotr_deck_base_append(&bank->colors,frame,&next);
    if(!status)
        status=dotr_deck_title_append(bank->media.materials,frame,next.packets,next.capacity,&next.bytes);
    if(!status && frame->library) status=layer(bank,DOTR_DECK_LIBRARY,&next);
    if(!status && frame->scroll>0) status=layer(bank,DOTR_DECK_DETAIL,&next);
    for(unsigned side=0;!status && side<2;++side) {
        status=dotr_deck_chrome_append(side && bank->leader ? bank->leader : bank->media.materials,frame,side,false,
                                       next.packets,next.capacity,&next.bytes);
        for(unsigned row=0;!status && row<DOTR_DECK_ROWS;++row)
            status=dotr_deck_row_append(&bank->colors,&bank->media.materials->icons,
                                        &bank->text,frame,side,row,&next);
        if(!status)
            status=dotr_deck_chrome_append(bank->media.materials,frame,side,true,
                                           next.packets,next.capacity,&next.bytes);
    }
    if(!status && frame->scroll<0) status=layer(bank,DOTR_DECK_DETAIL,&next);
    if(!status) ui->bytes=next.bytes;
    return status;
}

int dotr_gallery_bank_controls(const dotr_gallery_bank_t *bank, unsigned port,
                               dotr_field_packet_buffer_t *ui) {
    if(!bank || !ui || !bank->owner) return -EINVAL;
    if(bank->mode==8)
        return dotr_trade_prompts_append(bank->media.materials,&bank->view.trade.prompts,port,
                                          ui->packets,ui->capacity,&ui->bytes);
    if(bank->mode!=6 || port) return -EINVAL;
    if(bank->view.deck.mode>=7) return layer(bank,DOTR_DECK_DIALOG,ui);
    size_t used=ui->bytes;
    int status=dotr_deck_cursor_append(bank->media.materials,&bank->view.deck,
                                       ui->packets,ui->capacity,&used);
    if(!status)
        status=dotr_deck_hints_append(bank->media.materials,&bank->view.deck,
                                      ui->packets,ui->capacity,&used);
    if(!status) ui->bytes=used;
    return status;
}

int dotr_gallery_bank_compose(const dotr_gallery_bank_t *bank,dotr_field_packet_buffer_t *ui) {
    if(bank && bank->mode==8) return dotr_trade_append(bank,ui);
    if(!bank || !bank->owner || !ui || bank->mode!=6) return -EINVAL;
    dotr_field_packet_buffer_t next=*ui;
    int rc=dotr_gallery_bank_lists(bank,&next);
    if(!rc) rc=dotr_gallery_bank_ghosts(bank,&next);
    if(!rc) rc=dotr_gallery_bank_controls(bank,0,&next);
    if(!rc) ui->bytes=next.bytes;
    return rc;
}

int dotr_gallery_bank_map(const dotr_gallery_bank_t *b,dotr_field_packet_buffer_t *ui) {
    if(!b || !ui || !b->owner || (b->mode!=9 && b->mode!=13)) return -EINVAL;
    return dotr_setup_map_append(b->media.materials,&b->text,
                                 b->mode==9 ? &b->view.custom : NULL,
                                 b->mode==13 ? &b->view.editor : NULL,
                                 ui->packets,ui->capacity,&ui->bytes);
}

int dotr_gallery_bank_activate(const dotr_gallery_bank_t *bank) {
    if(!bank || !bank->mode || !bank->owner) return -EINVAL;
    if(bank->page && (bank->mode!=6 || bank->page->state!=COMPLETE || bank->page->failure ||
                      bank->page->owner!=bank->owner || !bank->page->refs))
        return -ESTALE;
    int status=dotr_duel_window_media_activate_panels(bank->owner,&bank->media);
    if(status) return status;
    for(unsigned i=0;i<DOTR_DECK_INKS;++i)
        if(pvr_set_pal_entries((bank->text.first_bank+i)*16,bank->text.palettes[i],16)<0)
            return errno ? -errno : -EIO;
    /* Rebind for every valid replay. The row producer itself has no page
     * attached yet and does not sample the strided target. */
    if(bank->page) pvr_txr_set_stride(STRIDE);
    return 0;
}
