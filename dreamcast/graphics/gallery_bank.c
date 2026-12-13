#include "gallery_bank.h"
#include <errno.h>
#include <string.h>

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
    int status=dotr_duel_windows_release(&bank->owner->assets,bank->media.windows.generation);
    if(!status) memset(bank,0,sizeof(*bank));
    return status;
}

int dotr_gallery_bank_capture(dotr_gallery_bank_t *bank, unsigned mode,
                              dotr_duel_window_media_t *owner, uint32_t medium,
                              unsigned first_ink) {
    if(!bank || !owner || !medium || (mode!=6 && mode!=8)) return -EINVAL;
    if(bank->owner) return -EBUSY;
    int status=mode==6 ? check_inks(owner,first_ink) : 0;
    if(status) return status;
    status=dotr_duel_window_media_acquire_panels(owner,medium,&bank->media);
    if(status) return status;
    bank->owner=owner;
    if(mode==6) {
        status=dotr_deck_text_bind(&bank->text,&owner->banner_font,first_ink);
        if(!status) {
            dotr_deck_materials(&bank->colors);
            status=dotr_deck_capture_live(&bank->view.deck);
        }
    } else {
        status=dotr_trade_prompts_capture(&bank->view.trade);
    }
    if(status) {
        int release=dotr_gallery_bank_retire(bank);
        return release ? release : status;
    }
    bank->mode=mode;
    return 0;
}

int dotr_gallery_bank_lists(const dotr_gallery_bank_t *bank, dotr_field_packet_buffer_t *ui) {
    if(!bank || bank->mode!=6 || !ui) return -EINVAL;
    const dotr_deck_frame_t *frame=&bank->view.deck;
    dotr_field_packet_buffer_t next=*ui;
    int status=dotr_deck_base_append(&bank->colors,frame,&next);
    for(unsigned side=0;!status && side<2;++side)
        for(unsigned row=0;!status && row<DOTR_DECK_ROWS;++row)
            status=dotr_deck_row_append(&bank->colors,&bank->media.materials->icons,
                                        &bank->text,frame,side,row,&next);
    if(!status) ui->bytes=next.bytes;
    return status;
}

int dotr_gallery_bank_controls(const dotr_gallery_bank_t *bank, unsigned port,
                               dotr_field_packet_buffer_t *ui) {
    if(!bank || !ui || !bank->owner) return -EINVAL;
    if(bank->mode==8)
        return dotr_trade_prompts_append(bank->media.materials,&bank->view.trade,port,
                                          ui->packets,ui->capacity,&ui->bytes);
    if(bank->mode!=6 || port) return -EINVAL;
    size_t used=ui->bytes;
    int status=dotr_deck_cursor_append(bank->media.materials,&bank->view.deck,
                                       ui->packets,ui->capacity,&used);
    if(!status)
        status=dotr_deck_hints_append(bank->media.materials,&bank->view.deck,
                                      ui->packets,ui->capacity,&used);
    if(!status) ui->bytes=used;
    return status;
}

int dotr_gallery_bank_activate(const dotr_gallery_bank_t *bank) {
    if(!bank || !bank->mode || !bank->owner) return -EINVAL;
    int status=dotr_duel_window_media_activate_panels(bank->owner,&bank->media);
    if(status || bank->mode==8) return status;
    for(unsigned i=0;i<DOTR_DECK_INKS;++i)
        if(pvr_set_pal_entries((bank->text.first_bank+i)*16,bank->text.palettes[i],16)<0)
            return errno ? -errno : -EIO;
    return 0;
}
