#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include "dreamcast/effect_dco_call.h"

static _Alignas(32) unsigned char work[DOTR_EFFECT_DCO_WORK_BYTES];
static unsigned calls;

int32_t dotr_play_c400(void *arg, int32_t mode) {
    assert(arg == work);
    ++calls;
    return mode < 0 ? 8 : 2;
}

int main(void) {
    dotr_effect_dco_call_t call = {
        .abi = DOTR_EFFECT_DCO_ABI, .card = 400,
        .work = work, .work_bytes = sizeof(work), .game_result = -1
    };
    assert(dotr_effect_dco_entry(NULL) == -EINVAL);
    call.abi++;
    assert(dotr_effect_dco_entry(&call) == -EINVAL);
    call.abi--;
    call.card++;
    assert(dotr_effect_dco_entry(&call) == -EINVAL);
    call.card--;
    call.work_bytes--;
    assert(dotr_effect_dco_entry(&call) == -EINVAL);
    call.work_bytes++;
    call.work = work + 1;
    assert(dotr_effect_dco_entry(&call) == -EINVAL);
    assert(calls == 0 && call.game_result == -1);
    call.work = work;
    assert(dotr_effect_dco_entry(&call) == 0 && call.game_result == 2);
    call.mode = -1;
    assert(dotr_effect_dco_entry(&call) == 0 && call.game_result == 8);
    assert(calls == 2);
}
