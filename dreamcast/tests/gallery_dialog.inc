/* Controlled asynchronous reader, hardware palette and final packet edges. */
static unsigned message,snapshots,inks,atlas_poll,cancel_wait,text_wait;
static uint32_t ink[16];
static const dotr_card_text_source_t catalogue;
int dotr_game_gallery_popup(dotr_card_popups_t *p) {
    ++snapshots;
    if(message) {
        p->count=1;
        p->dialogs[0]=(dotr_card_popup_t){.kind=20,.slot=3,.message=message};
    }
    return 0;
}
const dotr_card_text_source_t *dotr_card_catalogue(void) { return &catalogue; }
const uint32_t *dotr_card_palette(void) { return ink; }
int pvr_set_pal_entries(uint32_t start,const uint32_t *data,size_t count) {
    CHECK(start==34*16 && data==ink && count==16);
    ++inks;
    return 0;
}
int dotr_card_text_attach(dotr_card_text_scene_t *d,unsigned b) {
    CHECK(!d->state && b==34); d->state=1; return 0;
}
int dotr_card_frame_read(dotr_card_frame_io_t *a,dotr_card_text_scene_t *d,uint32_t m) {
    CHECK(m==scene->epoch && !a->read.request && !d->frame.atlas.vram);
    d->frame.atlas.vram=ink;
    a->read.request=a;
    return 0;
}
int dotr_card_frame_poll(dotr_card_frame_io_t *a,uint32_t m) {
    CHECK(m==scene->epoch && a->read.request);
    if(atlas_poll++==0) return -EAGAIN;
    a->read.request=NULL;
    return 0;
}
void dotr_card_frame_cancel(dotr_card_frame_io_t *a) { CHECK(a->read.request); }
int dotr_card_text_prepare(dotr_card_text_scene_t *d,const dotr_card_text_source_t *s,
                            const dotr_card_popups_t *p) {
    static dotr_card_text_asset_t assets[3];
    unsigned i=p->dialogs[0].slot;
    CHECK(i<3 && p->count==1 && s==&catalogue && d->frame.atlas.vram);
    if(text_wait) { --text_wait; return -EAGAIN; }
    assets[i].message=p->dialogs[0].message;
    d->slots[i].asset=&assets[i];
    return 0;
}
int dotr_card_frame_load_saving(dotr_card_frame_t *f) { CHECK(f->atlas.vram); return 0; }
int dotr_card_popup_pack(const dotr_card_text_scene_t *d,const dotr_card_popup_t *p,
                         unsigned age,unsigned sel,dotr_card_commands_t *cmd) {
    CHECK(!age && !sel && d->slots[p->slot].asset->message==p->message);
    cmd->bytes=32;
    memset(cmd->data,p->message,32);
    return 0;
}
int dotr_card_text_cancel(dotr_card_text_scene_t *d) {
    CHECK(d->state);
    if(cancel_wait) { --cancel_wait; return -EAGAIN; }
    return 0;
}
int dotr_card_text_close(dotr_card_text_scene_t *d) { CHECK(d->state); return 0; }

static void dialog_checks(void) {
    const void *a,*b,*c;
    used=snapshots=0;
    CHECK(!dotr_trade_enter() && !dotr_deck_poll());
    message=0x9d6;
    CHECK(driver->prepare(8)==-EAGAIN);
    message=0x9d7;
    CHECK(!driver->prepare(8) && snapshots==1 && !driver->capture(8,&a));
    CHECK(!driver->prepare(8) && !driver->capture(8,&b));
    CHECK(!driver->prepare(8) && !driver->capture(8,&c));
    CHECK(lookup(a)->message.dialogs[0].slot!=lookup(b)->message.dialogs[0].slot);
    CHECK(lookup(b)->message.dialogs[0].slot==lookup(c)->message.dialogs[0].slot);
    CHECK(((unsigned char *)lookup(a)->packets)[262144]==0xd6);
    CHECK(((unsigned char *)lookup(b)->packets)[262144]==0xd7);
    CHECK(!driver->submit(a,NULL,0,NULL) && !driver->submit(b,NULL,0,NULL));
    CHECK(!driver->submit(a,NULL,0,NULL) && inks==3);
    driver->release(b); driver->release(c);
    text_wait=cancel_wait=1;
    message=0x9d8;
    CHECK(driver->prepare(8)==-EAGAIN);
    CHECK(dotr_deck_leave()==-EAGAIN && scene->pending && scene->dialog);
    CHECK(dotr_deck_leave()==-EBUSY && scene->dialog);
    driver->release(a);
    CHECK(!dotr_deck_leave());
    used=0; desired=2; message=0x9d4;
    CHECK(!dotr_custom_enter() && !dotr_deck_poll());
    CHECK(driver->prepare(9)==-EAGAIN);
    desired=698;
    CHECK(driver->prepare(9)==-EAGAIN);
    CHECK(!driver->prepare(9) && !driver->capture(9,&a) && lookup(a)->bytes==64);
    driver->release(a);
    CHECK(!dotr_deck_leave());
    message=0;
}
