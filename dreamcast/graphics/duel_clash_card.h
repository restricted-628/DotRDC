#ifndef DOTR_DUEL_CLASH_CARD_H
#define DOTR_DUEL_CLASH_CARD_H

#include "duel_field_card_media.h"

/* Activation and damage cards use the two spare hand slots per frame. Their logical UVs
 * remain in full-size card space. Only the backing resolution changes. */
enum { DOTR_CLASH_DETAIL = 0x80 };
int dotr_clash_canvas(uint16_t *canvas, const dotr_duel_card_material_t *material,
                      const dotr_duel_card_art_view_t *art);
int dotr_clash_prepare(dotr_duel_field_card_media_t *owner, const dotr_duel_small_card_key_t *key,
                       const dotr_duel_card_material_t *material, dotr_model_verify_t verify);
int dotr_clash_compose(dotr_duel_field_card_media_t *owner,
                       const dotr_duel_card_material_t *material,
                       const dotr_duel_card_art_view_t *art);
int dotr_hand_slot_find(dotr_duel_small_card_cache_t *owner, const dotr_duel_small_card_key_t *key,
                        dotr_duel_small_card_loan_t *out);
int dotr_hand_slot_publish(dotr_duel_small_card_cache_t *owner, const dotr_duel_small_card_key_t *key,
                           const uint16_t *scratch, dotr_duel_small_card_loan_t *out);

#endif
