/* Real leader lookup, destiny rule and per-player flag storage. */
#include "common.h"

typedef struct {
    u16 card[4];
    s16 weight[4];
    s32 event[4], rc;
    u8 flag, peer, pad[2];
} Observation;
_Static_assert(sizeof(Observation)==40, "sim dump ABI");
static Observation seen[9][22][2][2];
static s32 hands[6][2][9];
static _Alignas(16) u8 view_state[0x8c0]; /* SzView_Create storage */
static const s32 seeds[6]={61,90,41,70,61,70};

__attribute__((noinline)) int destiny_done(void) { return 0; }

int main(void) {
    for (int row=0; row<9; ++row)
        for (int kind=0; kind<22; ++kind)
            for (int mode=0; mode<2; ++mode) {
                int side=(row+kind+mode)&1, other=1-side;
                duelState.s.turnOwner=other;  /* distinguish owner from draw recipient */
                duelUnits[side][0].slot=0;
                SzDuel_SetUnitKind(side,0,kind);
                SzDuel_SetDestinyFlag(other,0x83);
                SzDuel_SetDestinyFlag(side,row | (mode<<4));
                for (int repeat=0; repeat<2; ++repeat) {
                    Observation *o=&seen[row][kind][mode][repeat];
                    for (int j=0; j<4; ++j) {
                        o->card[j]=0xa55a; o->weight[j]=-777; o->event[j]=555;
                    }
                    o->rc=Ta_GetDestinyDraw(side,o->card,o->weight, mode ? 0 : (s32)o->event);
                    o->flag=SzDuel_InqDestinyFlag(side);
                    o->peer=SzDuel_InqDestinyFlag(other);
                }
            }
    /* Drive the actual hand dealer across both weighted-choice boundaries.
     * Row 8 falls back to the deck; flag 0 is an ordinary draw. */
    views[0]=(s32)view_state;
    for (int i=0; i<6; ++i) {
        int side=i&1;
        SzDuel_SetUnitKind(side,0,0);
        SzDuel_InitDeck(side);
        SzDuel_SetDeck(side,0,17); SzDuel_SetDeck(side,1,18);
        SzDuel_SetDestinyFlag(side,i<4 ? 1 : (i==4 ? 8 : 0));
        for (int j=0; j<2; ++j) {
            SzDuel_InitHand(side);
            for (int k=0; k<4; ++k) SzDuel_AddHand(side,k+1);
            duelState.b[0xd49]=4;
            func_0019A5B0(seeds[i]);
            lSzDuel_InitHandUp(side,1);
            for (int k=0; k<5; ++k) hands[i][j][k]=SzDuel_InqHand(side,k);
            hands[i][j][5]=SzDuel_GetDeckCount(side);
            hands[i][j][6]=SzDuel_InqDestinyFlag(side);
            hands[i][j][7]=func_0019A5C8();
            hands[i][j][8]=duelState.b[0xd4a];
        }
    }
    return destiny_done();
}
