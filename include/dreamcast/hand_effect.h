#ifndef DOTR_DC_HAND_EFFECT_H
#define DOTR_DC_HAND_EFFECT_H

/* The retail routine at 0026fc90 initializes 0x60 bytes and returns
 * slot n at 8+8*n. The returned EE address was in the callee's frame.
 * Give each native C call site its own enclosing-block lifetime instead:
 * the AI reads both words, sometimes across other calls. Never share a
 * global scratch record between players. */
typedef struct {
    _Alignas(16) unsigned char bytes[0x60];
} dotr_hand_card_info;

void SzDuel_InitCardInfo(void *info, int card);

static inline void *dotr_hand_effect_into(dotr_hand_card_info *info,
                                          int card, int index) {
    if(card == 999)
        return (void *)0;
    SzDuel_InitCardInfo(info->bytes, card);
    return info->bytes + 8 + 8 * index;
}

#define TaHand_GetCardEffect(card, index) \
    dotr_hand_effect_into(&(dotr_hand_card_info){0}, (card), (index))
#endif
