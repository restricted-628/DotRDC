/* Native storage and services for the recovered SzData subsystem. */
#include "profile.h"
#include <string.h>
u8 dotr_profiles[2][0xffa0] __attribute__((aligned(32)));
u8 profileZeroSide;
s32 playerNameOffset;
u16 StringBlob[18];
static u32 random_state, text_epoch;

void dotr_random_seed(u32 seed) {random_state=seed?seed:1;}
void dotr_profile_init(u32 seed) {
    dotr_random_seed(seed);
    text_epoch = 0;
    profileZeroSide = 0;
    playerNameOffset = 0;
    memset(StringBlob, 0, sizeof(StringBlob));
    StringBlob[2] = 0x8000; /* Valid empty encoded name, not an invented player. */
    SzData_Initialize();
}

bool dotr_profile_set_name(const u16 *encoded, size_t length) {
    if(!encoded || length == 0 || length > 16 || !(encoded[length-1] & 0x8000)) return false;
    for(size_t i=0; i+1<length; ++i) if(encoded[i] & 0x8000) return false;
    memset(StringBlob, 0, sizeof(StringBlob));
    memcpy(StringBlob+2, encoded, length*sizeof(*encoded));
    return true;
}

s64 func_0019A5C8(void) {
    /* Native deterministic serial provider; unsigned operations avoid overflow
     * UB. Retail RNG sequence compatibility is deliberately not claimed. */
    u32 x = random_state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    random_state = x;
    return x & 0x7fffffff;
}

void SzText_Free(s32 bank, s32 index) {
    /* No cached profile text is admitted yet. Consumers can use this epoch
     * when the native text renderer is connected. */
    (void)bank; (void)index;
    ++text_epoch;
}
u32 dotr_profile_text_epoch(void) { return text_epoch; }

CardConstInfo *SzDuel_GetCardConstInfo(s32 card) {
    if(card == 0x29f) card = 999;
    if(card < 0 || card >= 854) return NULL;
    return (CardConstInfo *)(gSzDuel_CardConstInfo + card*20);
}
_Static_assert(sizeof(CardConstInfo)==20, "constant-card ABI");
