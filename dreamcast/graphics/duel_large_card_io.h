#ifndef DOTR_DUEL_LARGE_CARD_IO_H
#define DOTR_DUEL_LARGE_CARD_IO_H

#include <stdbool.h>

#include "duel_large_card_canvas.h"
#include "model_range.h"

/* Return the source frame role, including the separately admitted backs. */
int dotr_duel_large_card_role(const dotr_duel_card_material_t *material, bool campaign_backs);

/* Packed field-only art and name. The name always follows the card ID,
 * not a temporary replacement picture. */
enum { DOTR_FIELD_FIRST_NAME = 320, DOTR_FIELD_NAMES = 854, DOTR_FIELD_READ = 4096 };
/* FLDFACE keeps the original field records first. A large effect reads
 * nine sectors of frame and one of name into the tail of its hand slot. */
enum {
    DOTR_CLASH_FRAME = 9 * DOTR_MODEL_SECTOR_BYTES,
    DOTR_CLASH_NAME = DOTR_MODEL_SECTOR_BYTES,
    DOTR_CLASH_START = DOTR_FIELD_NAMES * DOTR_FIELD_RECORD_BYTES,
    DOTR_CLASH_NAMES = DOTR_CLASH_START + 8 * DOTR_CLASH_FRAME,
    DOTR_FACE_FILE_BYTES = DOTR_CLASH_NAMES + DOTR_FIELD_NAMES * DOTR_CLASH_NAME,
    DOTR_CLASH_OFFSET = DOTR_SMALL_CARD_WORDS * 2 - DOTR_CLASH_FRAME - DOTR_CLASH_NAME,
};
int dotr_duel_field_face_begin(dotr_model_reader_t *reader, unsigned name,
                               void *window, dotr_model_verify_t verify, uint32_t *generation);
#endif
