#include <assert.h>
#include <string.h>
#include "dreamcast/hand_effect.h"

static int initializations;
void SzDuel_InitCardInfo(void *info, int card) {
    ++initializations;
    for(int i = 0; i < 5; ++i) {
        int words[2] = {card, i};
        memcpy((unsigned char *)info + 8 + 8*i, words, sizeof(words));
    }
}

int main(void) {
    int card = 31, slot = 0;
    const void *first = TaHand_GetCardEffect(card++, slot++);
    const void *last = TaHand_GetCardEffect(702, 4);
    int words[2];
    assert(card == 32 && slot == 1 && first != last);
    memcpy(words, first, sizeof(words));
    assert(words[0] == 31 && words[1] == 0);
    memcpy(words, last, sizeof(words));
    assert(words[0] == 702 && words[1] == 4);
    assert(TaHand_GetCardEffect(999, 0) == 0 && initializations == 2);
    return 0;
}
