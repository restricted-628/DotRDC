#include "dreamcast/title_state.h"

int dotr_title_state_matches(const void *data, size_t bytes) {
    return data && bytes == DOTR_TITLE_STATE_BYTES;
}
