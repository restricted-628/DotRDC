/* Gallery windows occupy PAL4 0..31, digits/buttons 32/33, deck text 48+.
 * No palette mutation during prepare: submit restores this bank on replay. */
enum { DIALOG_INK=34 };
typedef struct gallery_dialog {
    dotr_card_text_scene_t text;
    dotr_card_frame_io_t atlas;
    dotr_card_commands_t commands;
    unsigned start;
    bool saving;
} gallery_dialog_t;

static int freeze_dialog(frame_t *f) {
    dotr_card_popups_t view={0};
    int rc=dotr_game_gallery_popup(&view);
    if(rc) return rc;
    if(!view.count) {
        if(scene->dialog) scene->dialog->saving=false;
        f->frozen=true;
        return 0;
    }
    if(view.count!=1 || view.dialogs[0].slot!=3) return -EINVAL;
    if(!scene->dialog) {
        gallery_dialog_t *d=aligned_alloc(32,sizeof(*d));
        if(!d) return -ENOMEM;
        memset(d,0,sizeof(*d));
        rc=dotr_card_text_attach(&d->text,DIALOG_INK);
        if(rc) { free(d); return rc; }
        scene->dialog=d;
    }
    /* Logical popup 3 may change while two older frames still sample it.
     * Map to an immutable physical slot, sharing a hit even across banks. */
    gallery_dialog_t *d=scene->dialog;
    unsigned pinned=0;
    for(int i=0;i<BANKS;++i) {
        const dotr_card_popups_t *other=&scene->frames[i].message;
        if(other->count) pinned|=1u<<other->dialogs[0].slot;
    }
    int slot=-1;
    for(int i=0;i<BANKS;++i) {
        const dotr_card_text_asset_t *a=d->text.slots[i].asset;
        if(a && a->message==view.dialogs[0].message) { slot=i; break; }
        if(slot<0 && !(pinned&(1u<<i))) slot=i;
    }
    if(slot<0) return -EBUSY;
    view.dialogs[0].slot=slot;
    f->message=view;
    f->frozen=true;
    return 0;
}

static int prepare_dialog(frame_t *f) {
    int rc;
    if(!f->frozen && (rc=freeze_dialog(f))) return rc;
    if(!f->message.count || f->dialog_ready) return 0;
    gallery_dialog_t *d=scene->dialog;
    if(!d->text.frame.atlas.vram &&
       (rc=dotr_card_frame_read(&d->atlas,&d->text,scene->epoch))) return rc;
    if(d->atlas.read.request && (rc=dotr_card_frame_poll(&d->atlas,medium()))) return rc;
    if((rc=dotr_card_text_prepare(&d->text,dotr_card_catalogue(),&f->message))) return rc;
    bool saving=dotr_card_popup_is_saving(&f->message.dialogs[0]);
    if(saving) {
        if((rc=dotr_card_frame_load_saving(&d->text.frame))) return rc;
        unsigned now=(unsigned)timer_ms_gettime64();
        if(!d->saving) d->start=now;
        f->age=now-d->start;
    }
    d->saving=saving;
    f->dialog_ready=true;
    return 0;
}

static int append_dialog(const frame_t *f,dotr_field_packet_buffer_t *ui) {
    gallery_dialog_t *d=scene->dialog;
    int rc=dotr_card_popup_pack(&d->text,&f->message.dialogs[0],f->age,
                                f->message.selection,&d->commands);
    if(rc) return rc;
    if(ui->bytes>ui->capacity || d->commands.bytes>ui->capacity-ui->bytes) return -ENOSPC;
    memcpy((uint8_t *)ui->packets+ui->bytes,d->commands.data,d->commands.bytes);
    ui->bytes+=d->commands.bytes;
    return 0;
}

static int drain_dialog(void) {
    gallery_dialog_t *d=scene->dialog;
    if(!d) return 0;
    if(d->atlas.read.request) {
        dotr_card_frame_cancel(&d->atlas);
        int rc=dotr_card_frame_poll(&d->atlas,medium());
        if(rc==-EAGAIN || d->atlas.read.request) return -EAGAIN;
        /* A terminal reader failure also retires the unpublished surface. */
    }
    return dotr_card_text_cancel(&d->text);
}
