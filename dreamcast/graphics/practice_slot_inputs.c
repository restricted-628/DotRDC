#include "practice_assets.h"
#include "dreamcast/practice_model_groups.h"

#include <errno.h>

int dotr_practice_prepare_slots(const dotr_practice_assets_t *owner, uint32_t lease) {
    dotr_board_slot_t board[DOTR_PRACTICE_BOARD_COUNT];
    for(unsigned i = 0; i < DOTR_PRACTICE_BOARD_COUNT; ++i) {
        const unsigned slot = dotr_board_slot_number(i);
        const dotr_practice_model_asset_t *asset = dotr_practice_assets_model(owner, lease, slot);
        if(!asset || asset->slot != slot)
            return -ENODATA;
        board[i].root = asset->root;
        board[i].nodes = asset->node_count;
        for(unsigned j = 0; j < 8; ++j)
            board[i].frames[j] = asset->motion[j].frames;
    }
    return dotr_szmodel_publish_board(board);
}
