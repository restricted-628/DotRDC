#ifndef DOTR_SLOT_ROOM_H
#define DOTR_SLOT_ROOM_H

#include "dreamcast/slot_frame.h"
#include "gallery_bank.h"

enum { SLOT_FACES=13, SLOT_SHEETS=5 };
typedef struct {
    pvr_txr_surface_t surface;
    pvr_poly_hdr_t header;
    unsigned row,refs;
} dotr_slot_face_t;

typedef struct {
    dotr_slot_frame_t frame;
    dotr_slot_face_t *faces[SLOT_FACES]; /* four per reel, then the award */
    bool captured;
} dotr_slot_bank_t;

typedef struct {
    pvr_poly_hdr_t sheet[SLOT_SHEETS], eye, lamp, shade, flare;
} dotr_slot_materials_t;

typedef struct dotr_slot_room dotr_slot_room_t;
int dotr_slot_poll(dotr_slot_room_t **room);
int dotr_slot_prepare(dotr_slot_room_t *room,dotr_slot_bank_t *bank,const uint32_t *checksums);
int dotr_slot_drain(dotr_slot_room_t *room);
void dotr_slot_release(dotr_slot_bank_t *bank);
int dotr_slot_close(dotr_slot_room_t **room);
const dotr_slot_materials_t *dotr_slot_materials(const dotr_slot_room_t *room);
int dotr_slot_append(const dotr_gallery_bank_t *gallery,const dotr_slot_materials_t *m,
                     const dotr_slot_bank_t *bank,dotr_field_packet_buffer_t *ui);
#endif
