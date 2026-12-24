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
int dotr_duel_field_face_begin(dotr_model_reader_t *reader, unsigned name,
                               void *window, dotr_model_verify_t verify, uint32_t *generation);
#endif
