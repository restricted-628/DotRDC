/* Device edges only: the production owner checks the actual VQ bytes. */
uint32_t pvr_txr_surface_pvr_format(const pvr_txr_surface_t *s) {
    CHECK(s->vram && s->layout==PVR_TXR_SURFACE_VQ);
    return PVR_TXRFMT_VQ_ENABLE;
}
void pvr_poly_cxt_col(pvr_poly_cxt_t *c,pvr_list_t list) {
    CHECK(list==PVR_LIST_TR_POLY);
    memset(c,0,sizeof(*c));
}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *c,pvr_list_t list,int fmt,int w,int h,
                      pvr_ptr_t addr,pvr_filter_mode_t filter) {
    CHECK(fmt==PVR_TXRFMT_VQ_ENABLE && addr && w==h && filter==PVR_FILTER_NONE);
    pvr_poly_cxt_col(c,list);
}
void pvr_poly_compile(pvr_poly_hdr_t *h,const pvr_poly_cxt_t *c) {
    CHECK(c->depth.write==PVR_DEPTHWRITE_DISABLE);
    memset(h,0,sizeof(*h));
}
static unsigned spins,slot_row;
int dotr_slot_capture(dotr_slot_frame_t *f) {
    ++spins;
    f->reels[0].cards[0]=(dotr_slot_card_t){.card=slot_row,.height=96};
    f->reels[2].cards[3]=f->reels[0].cards[0];
    f->dialog=12;
    f->reward=slot_row;
    return 0;
}
int dotr_slot_append(const dotr_gallery_bank_t *g,const dotr_slot_materials_t *m,
                     const dotr_slot_bank_t *b,dotr_field_packet_buffer_t *ui) {
    CHECK(g->mode==15 && m && b->captured && ui->capacity>=32);
    CHECK(b->faces[0]==b->faces[11] && b->faces[11]==b->faces[12]);
    CHECK(b->faces[0]->row==b->frame.reward && b->faces[0]->refs>=3);
    ui->bytes=32;
    return 0;
}
static void slot_checks(void) {
#ifdef SLOT_DATA
    const void *a=NULL,*b=NULL,*c=NULL;
    unsigned io=reads;
    used=cancelled=damage=0;
    CHECK(!dotr_slot_enter() && !driver->accepts(15));
    for(unsigned i=0;i<9;++i) CHECK(dotr_deck_poll()==-EAGAIN);
    CHECK(!dotr_deck_poll() && reads==io+5 && driver->accepts(15));
    CHECK(driver->prepare(15)==-EAGAIN && spins==1);
    CHECK(!driver->prepare(15) && !driver->capture(15,&a) && spins==1);
    CHECK(!driver->prepare(15) && !driver->capture(15,&b) && spins==2 && reads==io+6);
    CHECK(((const frame_t *)b)->slot.faces[0]->refs==6);
    driver->release(a);
    slot_row=1;
    CHECK(driver->prepare(15)==-EAGAIN && !driver->prepare(15));
    CHECK(!driver->capture(15,&c) && spins==3 && reads==io+7);
    CHECK(((const frame_t *)b)->slot.faces[0]->row==0 && !driver->submit(b,NULL,0,NULL));
    CHECK(dotr_deck_leave()==-EBUSY && allocated==released+7);
    driver->release(b);
    driver->release(c);
    CHECK(!dotr_deck_leave() && allocated==released);
    CHECK(!dotr_slot_enter());
    for(unsigned i=0;i<9;++i) CHECK(dotr_deck_poll()==-EAGAIN);
    CHECK(!dotr_deck_poll());
    damage=1;
    CHECK(driver->prepare(15)==-EAGAIN && driver->prepare(15)==-EBADMSG);
    CHECK(!dotr_deck_leave() && allocated==released);
    damage=0;
    CHECK(!dotr_slot_enter() && dotr_deck_poll()==-EAGAIN);
    CHECK(dotr_deck_leave()==-EAGAIN && cancelled==1 && allocated==released+1);
    CHECK(!dotr_deck_leave() && allocated==released);
    used=cancelled=0;
#endif
}
