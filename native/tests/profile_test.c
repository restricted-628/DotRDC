#include "profile.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { printf("DOTR PROFILE FAIL line=%d: %s\n", __LINE__, #x); return 1; } } while(0)
int dotr_profile_selftest(void) {
    dotr_profile_init(0x12345678);
    for(int side=0; side<2; ++side) {
        CHECK(SzData_GetData(side) == dotr_profiles[side]);
        CHECK(SzData_GetCurrentDeck(side)==0);
        for(int d=0; d<3; ++d) {
            CHECK(SzData_GetLeader(side,d)==999);
            CHECK(SzData_GetDeckCount(side,d)==0);
        }
        for(int i=0; i<854; ++i) if(i!=0x29f) CHECK(SzData_GetBagCount(side,i,-1)==0);
        for(int i=0; i<245; ++i) CHECK(dotr_profiles[side][0xfea3+i]==7);
        for(int i=0; i<3; ++i) CHECK(SzData_GetOption(side,i)==1);
    }
    CHECK(SzData_SetOption(0,0,0)==1 && SzData_GetOption(1,0)==1);
    CHECK(SzData_GetOption(0,3)==-1 && SzData_SetOption(0,3,1)==0);
    SzData_SetRoseFlag(1);
    CHECK(SzData_GetData(1)==dotr_profiles[0] && SzData_GetOption(1,0)==0);
    SzData_SetRoseFlag(0);
    const u16 name[]={1,2,0x8003};
    CHECK(dotr_profile_set_name(name,3));
    CHECK(!dotr_profile_set_name(name,2));
    for(int side=0; side<2; ++side) {
        for(int deck=0; deck<51; ++deck) {
            SzData_SetupFromConstDeck(side,deck);
            CHECK(SzData_GetLeader(side,0)==SzData_GetConstDeck(deck,0));
            CHECK(SzData_GetDeckCount(side,0)==40);
            int cost=0;
            for(int slot=0; slot<40; ++slot) {
                int id=SzData_GetCardNo(side,0,slot);
                CHECK(id==SzData_GetConstDeck(deck,slot+1));
                CardConstInfo *card=SzDuel_GetCardConstInfo(id);
                CHECK(card!=NULL);
                cost+=card->deckCost;
            }
            CHECK(SzData_GetDeckCost(side,0)==cost);
            CHECK(SzData_CalcDeckCost(side,0)==cost);
            int id=SzData_GetCardNo(side,0,0);
            CHECK(SzData_PullDeck(side,0,0)==1);
            CHECK(SzData_GetDeckCount(side,0)==39);
            CHECK(SzData_PushDeck(side,0,id)==1 && SzData_GetDeckCount(side,0)==40);
            int leader=SzData_GetLeader(side,0);
            CHECK(SzData_PullDeckLeader(side,0)==1);
            CHECK(SzData_PushDeckLeader(side,0,leader)==1);
        }
        for(int rank=0; rank<13; ++rank) {
            CHECK(SzData_SetRankDirect(side,0,rank)==rank);
            CHECK(SzData_GetRank(side,0)==rank);
            CHECK(SzData_SetRank(side,0)==rank);
            CHECK(SzData_SetRankDirect(side,1,rank)==rank); /* 76-byte stride: only 4-byte aligned. */
            CHECK(SzData_GetRank(side,1)==rank);
        }
        for(int card=0; card<854; ++card) if(card!=0x29f) {
            CHECK(SzData_SetPassFlag(side,card,1)==1 && SzData_GetPassFlag(side,card)==1);
            CHECK(SzData_SetPassFlag(side,card,0)==1 && SzData_GetPassFlag(side,card)==0);
            CHECK(SzData_SetLookFlag(side,card,1)==1 && SzData_GetLookFlag(side,card)==1);
        }
        for(int t=0; t<22; ++t) {
            CHECK(SzData_SetTreasureFlag(side,t,1)==1 && SzData_GetTreasureFlag(side,t)==1);
            CHECK(SzData_SetTreasureFlag(side,t,0)==1 && SzData_GetTreasureFlag(side,t)==0);
        }
    }
    CHECK(dotr_profile_text_epoch()==306);
    SzData_SetupFromConstDeck(0,-1);
    SzData_SetupFromConstDeck(0,51);
    CHECK(dotr_profile_text_epoch()==306); /* Rejected before indexing the table. */
    SzData_ClearData(0);
    CHECK(SzData_AddBag(0,0,10)==0); /* No profile owner yet. */
    CHECK(SzData_AddBag2(0,123,456,10)==1);
    CHECK(SzData_AddBag2(0,123,456,10)==0); /* Duplicate serial rejected. */
    for(int i=1;i<9;++i) CHECK(SzData_AddBag2(0,123,456+i,10)==1);
    CHECK(SzData_GetBagCount(0,10,-1)==9);
    CHECK(SzData_AddBag2(0,123,999,10)==0); /* Full card's nine-slot trunk. */
    CHECK(SzData_DelBag(0,10)==1 && SzData_GetBagCount(0,10,-1)==8);
    CHECK(SzData_GetConstDeck(-1,0)==-1 && SzData_GetConstDeck(51,0)==-1);
    CHECK(SzDuel_GetCardConstInfo(999)==NULL && SzDuel_GetCardConstInfo(0x29f)==NULL);
    for(int i=0;i<854;++i) {
        int id=SzDuel_Xax2New(i);
        if(id!=999) CHECK(SzDuel_New2Xax(id)==i);
    }
    puts("DOTR PROFILE TEST PASS: both profiles, all 51 decks per side, deck costs, ownership, ranks, flags and card IDs");
    return 0;
}
