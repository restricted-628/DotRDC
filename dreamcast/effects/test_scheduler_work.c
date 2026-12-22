/* Host: build with -DDOTR_DCO_SHARED_WINDOW, stock_scheduler.c and
 * resident_effect_owner.c. Run with address/undefined sanitizers. */
#include "stock_scheduler.h"
#include "shared_effect_window.h"
#include "dreamcast/effect_dco_call.h"
#include <assert.h>
#include <errno.h>
#include <stddef.h>

static _Alignas(32) unsigned char fixed[DOTR_FIXED_EFFECT_SLOTS][DOTR_EFFECT_DCO_WORK_BYTES];
static unsigned char *seen[24];
static int busy, delayed, completions;

static int acquire(void *ctx, uint32_t member, dotr_effect_image_t *image) {
    (void)ctx;
    if (busy) return -EAGAIN;
    *image = (dotr_effect_image_t){seen, member + 1};
    return 0;
}

static int release(void *ctx, const dotr_effect_image_t *image) {
    (void)ctx;
    (void)image;
    return delayed ? -EAGAIN : 0;
}

const dotr_effect_provider_t dotr_shared_effect_provider = {acquire, release, NULL};
int dotr_shared_effect_has(unsigned group, unsigned card) {
    return group == 0 && card == 612;
}
int dotr_shared_effect_matches(const dotr_effect_image_t *image, unsigned group, unsigned card) {
    return image->generation == card + 1 && group == 0;
}
int dotr_shared_effect_call(void *work, const dotr_effect_image_t *image,
                            void *ctx, int32_t *result) {
    (void)image;
    int slot = *(int32_t *)ctx;
    unsigned char *p = work;
    assert(!((uintptr_t)p & 31));
    assert(!p[0] && !p[DOTR_EFFECT_DCO_WORK_BYTES-1]);
    seen[slot] = p;
    p[0] = p[DOTR_EFFECT_DCO_WORK_BYTES-1] = slot + 1;
    *result = slot;
    return 0;
}
static void done(int slot) {
    assert(dotr_pilot_close(slot, 1) == -EAGAIN);
    assert(seen[slot][0] == slot + 1);
    ++completions;
}

int main(void) {
    assert(dotr_shared_begin(0, 0, 612, NULL) == -EINVAL);
    busy = 1;
    assert(dotr_shared_begin(23, 0, 612, NULL) == -EAGAIN);
    assert(!dotr_pilot_is_owned(23));
    busy = 0;
    for (int s = 0; s < 24; ++s) {
        int32_t result;
        void *p = s < DOTR_FIXED_EFFECT_SLOTS ? fixed[s] : NULL;
        assert(!dotr_shared_begin(s, 0, 612, p));
        assert(!dotr_pilot_invoke(s, s, &result) && result == s);
        assert(!dotr_pilot_publish(s, done, s, NULL));
    }
    delayed = 1;
    for (int s = 0; s < 24; ++s) {
        assert(dotr_pilot_close(s, 1) == -EAGAIN);
        assert(dotr_shared_begin(s, 0, 612, NULL) == -EBUSY);
        assert(seen[s][DOTR_EFFECT_DCO_WORK_BYTES-1] == s + 1);
    }
    delayed = 0;
    dotr_pilot_service_closes();
    assert(completions == 24);
    for (int s = 0; s < 24; ++s) assert(!dotr_pilot_is_owned(s));
    assert(!dotr_shared_begin(23, 0, 612, NULL));
    int32_t result;
    assert(!dotr_pilot_invoke(23, 23, &result));
    assert(!dotr_pilot_close(23, 0));
    return 0;
}
