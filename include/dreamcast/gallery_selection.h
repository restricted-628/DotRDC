#ifndef DOTR_GALLERY_SELECTION_H
#define DOTR_GALLERY_SELECTION_H

#include "dreamcast/native_picture.h"

/* Deck and trade share the original Basic-detail card-to-picture mapping.
 * The collectors return an ordered bitmask indexed by pane side. */
int dotr_native_basic_detail_picture(int card, int left, unsigned side,
                                     dotr_native_picture_t *picture);
int dotr_native_profile_detail_picture(int card, int left, unsigned side,
                                      unsigned player, dotr_native_picture_t *picture);
unsigned dotr_native_deck_detail_pictures(dotr_native_picture_t pictures[2]);
unsigned dotr_native_trade_detail_pictures(dotr_native_picture_t pictures[2]);

#endif
