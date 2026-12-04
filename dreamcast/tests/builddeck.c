/* Real deck setup, sort, ghost and profile code. Expected card order comes
   independently from the original ELF and the saved fixture's insertion order. */
#include "common.h"
#include "deck_oracle.h"

static volatile unsigned cases, failures, first_bad;
static void expect(int ok) {
    ++cases;
    if (!ok) { if (!failures) first_bad = cases; ++failures; }
}
/* Unrelated sound option 2 shares SzData_SetOption with language option 0.
   This fixture must never invoke it; it is not a sound provider. */
s32 __wrap_SzSound_SetOutput(s32 stereo) { (void)stereo; expect(0); return 0; }

static void list(const u16 *actual, const u16 *expected, int count, int capacity) {
    for (int i=0; i<capacity; ++i) expect(actual[i] == (i<count ? expected[i] : 999));
}

__attribute__((noinline)) int builddeck_result(void) { return failures != 0; }
int main(void) {
    for (int language=0; language<2; ++language) {
        const int side = 1, selected = 2;
        unsigned char *scratch = dotr_campaign_work;
        const int extra[] = {42,77,96,501};
        SzData_SetRoseFlag(language);
        SzData_ClearData(0);
        SzData_ClearData(1);
        expect(SzData_SetOption(0,0,language));
        expect(SzData_SetOption(1,0,!language));  /* language source is profile of side 0 */
        expect(SzData_SetCurrentDeck(side,selected));
        expect(SzData_AddBag2(side,17,5000,853));
        expect(SzData_PushDeckLeader(side,selected,853));
        for (int i=0;i<40;++i) {
            int card=4+37*(i%20);
            expect(SzData_AddBag2(side,17,8000+i,card));
            expect(SzData_PushDeck(side,selected,card));
        }
        for (int i=0;i<4;++i) expect(SzData_AddBag2(side,17,1000+i,extra[i]));
        __builtin_memset(scratch,0xa5,0x720);
        SzDuel_InitBuildDeck(side);
        const u16 *bag=(u16 *)scratch, *deck=(u16 *)(scratch+0x6ac);
        expect(duelState.s.trunkList==bag && duelState.s.deckList==deck);
        expect(*(u8 **)(duelState.b+0x6d0)==scratch+0x6fe);
        expect(*(u8 **)(duelState.b+0x6d4)==(language ? gSzDuel_NameIndex1 : gSzDuel_NameIndex0));
        expect(duelState.s.trunkCount==25 && duelState.s.deckCount==41);
        expect(duelState.s.player==side && duelState.s.depth==0xfffff8);
        expect(SzData_GetDeckCost(side,selected)==fixture_cost);
        expect(deck[0]==853 && deck[1]!=853);
        list(bag,initial_bag,25,854);
        list(deck+1,initial_deck,40,40);

        /* Deliberately repeat the first key. The final number key must
           still run on equal class or AP; neither sort may move the leader. */
        u8 *keys=duelState.b+0xcb6;
        keys[0]=keys[1]=4; keys[2]=10;
        keys[3]=keys[4]=2; keys[5]=10;
        lSzDuel_SortBag(); lSzDuel_SortDeck();
        list(bag,class_bag,25,854);
        list(deck+1,ap_deck,40,40);
        expect(deck[0]==853);

        keys[0]=keys[1]=keys[3]=keys[4]=1;
        lSzDuel_SortBag(); lSzDuel_SortDeck();
        list(bag,name_bag[language],25,854);
        list(deck+1,name_deck[language],40,40);
        expect(deck[0]==853);
        /* Rebuild adds one new trunk entry and removes a different one.
           It must clamp the five-row scroll window without changing the deck. */
        expect(SzData_ClearCardInfo(SzData_GetCardInfo(side,77,0)));
        expect(SzData_AddBag2(side,17,4000,311));
        duelState.s.trunkTop = 127;
        lSzDuel_ReBuildBag();
        expect(duelState.s.trunkTop == 20 && duelState.s.trunkCount == 25);
        list(bag,rebuilt[language],25,854);
        list(deck+1,name_deck[language],40,40);

        /* Init clears only each ghost's state byte. Allocate all eight
           with distinct bit patterns, then ensure a ninth changes nothing. */
        for (int i=0;i<8;++i) {
            u8 *p=scratch + 0x6fe + i*4;
            expect(p[0]==0xa5 && p[1]==0xa5 && p[2]==0 && p[3]==0xa5);
            expect(lSzDuel_ReqGhostCard(300+i,8+i,i&1,(i>>1)&1,(i>>2)&1)==1);
        }
        expect(lSzDuel_ReqGhostCard(450,31,1,1,1)==0);
        for (int i=0;i<8;++i) {
            u8 *p=scratch + 0x6fe + i*4;
            expect(*(u16 *)p == 300+i && p[2]==0x80 && p[3]==(8+i+(i<<5)));
        }
        expect(scratch[0x71e]==0xa5 && scratch[0x71f]==0xa5 && deck[0]==853);
        expect(SzData_GetLeader(side,selected)==853);
        for (int i=0;i<40;++i) expect(SzData_GetCardNo(side,selected,i)==4+37*(i%20));
    }
    return builddeck_result();
}
