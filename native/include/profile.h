#ifndef DOTR_PROFILE_H
#define DOTR_PROFILE_H
#include "resident.h"
#include "profile_api.h"
typedef uint64_t u64;
typedef struct CardConstInfo {
    u8 kind, kindOfs, lvAttr, deckCost;
    u16 effectId, xaxId, apWithFlags, dpWithFlags;
    u8 password[8];
} CardConstInfo;
extern u8 dotr_profiles[2][0xffa0];
extern u8 profileZeroSide;
extern u16 gSzData_ConstDeck[51][41], rankExpTable[13], AlternateCardIds[854];
extern u16 dotr_special_cards[48], dotr_treasures[44];
extern u8 gSzDuel_CardConstInfo[854*20];
extern s32 playerNameOffset;
extern u16 StringBlob[18];
void dotr_random_seed(u32 seed);
s64 func_0019A5C8(void);
void SzText_Free(s32 bank, s32 index);
CardConstInfo *SzDuel_GetCardConstInfo(s32 card);
s32 SzDuel_Xax2New(s32 number);
s32 SzDuel_New2Xax(s32 card);
static inline s32 SzData_Side(s32 player) { return profileZeroSide == player ? 0 : 1; }
void dotr_profile_init(u32 seed);
bool dotr_profile_set_name(const u16 *encoded, size_t length);
u32 dotr_profile_text_epoch(void);
int dotr_profile_selftest(void);
#endif
