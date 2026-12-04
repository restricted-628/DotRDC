/* Execute the game initialization and profile accessors, not a file-save mock.
 * The expected byte ranges are from the NTSC-U initializer's EE store loops. */
#include "common.h"
#include "profile_oracle.h"
extern u8 dotr_profile_bytes[], saveProfiles[], saveProfiles_2[], profileZeroSide;
extern u8 g_vec_temp[], D_0030FF00[], g_rand_f[], D_0028BC10[];
extern u16 rankExpTable[], D_002D0868;
static volatile unsigned cases, failures;
static void check(int truth) { ++cases; failures+=!truth; }
static u8 expected(u32 off) {
    if(off<0xfd88) {
        unsigned lane=off%0x4c;
        return lane<72 && (lane&7)==7 ? 0xc0:0;
    }
    if(off<0xfd92 || (off>=0xfd94 && off<0xfe90 && (off-0xfd94)%0x54<82))
        return (off&1)?3:0xe7;
    if(off>=0xfea3 && off<0xfea3+245) return 7;
    return off==0xff9c?0x3c:0;
}
__attribute__((noinline)) int dotr_profiles_result(void) { return failures!=0; }
#ifdef DOTR_PROFILE_DISC
extern int printf(const char *,...);
#endif
int main(void) {
    check((void *)dotr_profile_bytes==(void *)saveProfiles && (void *)saveProfiles==(void *)saveProfiles_2);
    check((void *)D_0030FF00==(void *)g_vec_temp && !((u32)g_vec_temp&15));
    for(unsigned i=0;i<64;++i) D_0030FF00[i]=(u8)(3*i+1);
    unsigned bad=0;for(unsigned i=0;i<64;++i) bad+=g_vec_temp[i]!=(u8)(3*i+1);
    check(!bad && (void *)D_0028BC10==(void *)g_rand_f && rankExpTable+12==&D_002D0868);
    __builtin_memset(dotr_profile_bytes,0xa5,2*0xffa0);
    SzData_SetRoseFlag(1); SzData_Initialize();
    check(profileZeroSide==1);
    for(unsigned side=0;side<2;++side) {
        u8 *data=SzData_GetData(side);
        check(data==dotr_profile_bytes+(1-side)*0xffa0);
        bad=0;
        for(unsigned off=0;off<0xffa0;++off) bad+=data[off]!=expected(off);
        check(!bad && SzData_GetCurrentDeck(side)==0 && SzData_GetLeader(side,2)==999);
        check(SzData_GetOption(side,0)==1 && SzData_GetOption(side,1)==1 && SzData_GetOption(side,2)==1);
    }
    check(SzData_SetCurrentDeck(0,2) && SzData_GetCurrentDeck(0)==2 && SzData_GetCurrentDeck(1)==0);
    check(!SzData_SetCurrentDeck(0,3) && SzData_GetCurrentDeck(0)==2 && SzData_GetCurrentDeck(2)==-1);
    check(SzData_SetTreasureFlag(0,21,1) && SzData_GetTreasureFlag(0,21) && !SzData_GetTreasureFlag(1,21));
    check(!SzData_SetTreasureFlag(0,22,1) && SzData_SetTreasureFlag(0,21,0) && !SzData_GetTreasureFlag(0,21));
    for(int rank=0;rank<13;++rank) {
        check(SzData_SetRankDirect(1,37,rank)==rank && SzData_GetRank(1,37)==rank &&
              SzData_GetRank(0,37)==0 && SzData_SetRank(1,37)==rank);
    }
    check(SzData_SetRankDirect(1,37,13)==-1 && SzData_GetRank(1,37)==12);
    SzData_SetRoseFlag(0);
    check(SzData_GetCurrentDeck(1)==2 && SzData_GetRank(0,37)==12);
    u32 hash=2166136261u;
    for(int d=0;d<51;++d) for(int slot=0;slot<41;++slot) {
        unsigned v=SzData_GetConstDeck(d,slot);
        hash=(hash^(v&255))*16777619u; hash=(hash^(v>>8))*16777619u;
    }
    check(hash==DECK_HASH && SzData_GetConstDeck(-1,0)==-1 && SzData_GetConstDeck(51,0)==-1 &&
          SzData_GetConstDeck(0,-1)==-1 && SzData_GetConstDeck(0,41)==-1);
#ifdef DOTR_PROFILE_DISC
    printf("DOTR profiles %s cases=%u failures=%u\n",failures?"FAIL":"PASS",cases,failures);
#endif
    return dotr_profiles_result();
}
