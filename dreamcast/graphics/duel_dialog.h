#ifndef DOTR_DUEL_DIALOG_H
#define DOTR_DUEL_DIALOG_H

#include "dreamcast/practice_entry.h"
#include "deck_content.h"
#include "retained_field.h"

int dotr_duel_modal_append(const dotr_duel_panel_materials_t *, const dotr_duel_modal_t *,
                           const dotr_deck_art_t *, dotr_field_packet_buffer_t *);
int dotr_duel_notice_append(const dotr_duel_panel_materials_t *, const dotr_practice_after_t *,
                            dotr_field_packet_buffer_t *);
int dotr_duel_detail_append(const dotr_duel_panel_materials_t *, const dotr_practice_after_t *,
                            const dotr_deck_art_t *, dotr_field_packet_buffer_t *);
#endif
