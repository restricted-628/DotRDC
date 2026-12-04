/* Real duelist, rule, board and unit code over in-memory game records. */
#include "common.h"

MapInfo boardSquares[7][7];
Unit duelUnits[3][11];
DuelStateBytes duelState;
static volatile unsigned cases, failures;
static int search_result;
static void check(int ok) { ++cases; failures+=!ok; }

/* No model ID is presented in the side/slot tests. Catch accidental use. */
s8 SzModel_GetModelType(s32 id) { (void)id; ++failures; return -1; }
/* The attribute condition tested here does not do an equip lookup. */
s32 Do_Chk_Enc(s32 card,s32 equip) {(void)card;(void)equip;++failures;return 999;}
/* Test Joey's ABI boundary: every operand (including the caller's two
 * defaults) must arrive before the full signed search result returns. */
s32 TaLogic_GetNearUnit(s32 a,s32 b,s32 c,s32 d,s32 e,s32 f,s32 g,s32 h,
        s32 i,u16 j,s32 k,s32 l,s32 m,s32 view,s32 power,s32 n) {
    check(a==1 && b==2 && c==3 && d==4 && e==5 && f==6 && g==7 && h==8 &&
          i==9 && j==10 && k==11 && l==12 && m==13 && view==0 && power==2000 && n==14);
    return search_result;
}
__attribute__((noinline)) int dotr_board_ai_result(void) { return failures!=0; }
int main(void) {
    static const int ex[]={0x303,0x404,0x402,0x503};
    Unit card={0},piece={0};
    for(int side=0;side<2;++side) {
        Unit *leader=&duelUnits[side][0];
        leader->team=side;leader->slot=0;leader->locCol=3;leader->locRow=4;
        for(int mask=0;mask<16;++mask) {
            int want=-1;
            for(int i=3;i>=0;--i) {
                boardSquares[ex[i]>>8][ex[i]&255].unit=(mask&(1<<i))?&piece:0;
                if(!(mask&(1<<i))) want=ex[i];
            }
            for(int id=0x36;id<0x3a;++id) {
                card.cardNo=id;
                check(TaLogic017_GetSummonPiece(side,0,&card,0)==want);
            }
        }
        for(int mask=0;mask<4;++mask) {
            boardSquares[3][2].unit=(mask&1)?&piece:0;
            boardSquares[3][4].unit=(mask&2)?&piece:0;
            for(int id=821;id<=824;id+=3) {
                card.cardNo=id;
                check(TaLogic017_GetSummonPiece(side,0,&card,0)==
                      (!(mask&1)?0x302:!(mask&2)?0x304:-1));
            }
        }
        leader->locCol=4;
        check(TaLogic017_GetSummonPiece(side,0,&card,0)==-1);
        check(TaLogic017_GetSummonPiece(side,0,0,0)==-1);
        /* A record pointer in a square is not a live unit if its slot is 11. */
        leader->locCol=3;piece.slot=11;
        check(TaLogic017_GetSummonPiece(side,0,&card,0)==0x302);
        piece.slot=0;
        for(int i=0;i<11;++i) {
            u32 bit=1u<<((side?10:21)-i);
            check((u32)ConvUnitIDtoFlagList(0,side,i)==bit);
            check((u32)ConvUnitIDtoFlagList_OFF(0x3fffff,side,i)==(0x3fffff^bit));
        }
    }
    for(int w=-2;w<36;++w)
        check(Ta_ConvBitLengthToNumericLength(w)==
            (w<=0?0:w>=31?0x7fffffff:(s32)((1u<<w)-1)));
    piece.kind=0;piece.attr=1;
    for(int owner=0;owner<2;++owner) for(int invert=0;invert<2;++invert) {
        piece.team=owner;((u8 *)&piece)[0x57]=invert<<1;
        for(int target=0;target<2;++target) for(int mode=0;mode<4;++mode) {
            int ally=(owner^invert)==target;
            check(Ta_GetUnitAgreeWithVarInfo(&piece,target,mode,21)==
                  (mode==1?ally:mode==2?!ally:mode==3));
        }
    }
    for(search_result=-1;search_result<=3;++search_result)
        check(TaLogic015_GetNearUnit(1,2,3,4,5,6,7,8,9,10,11,12,13,14)==search_result);
    return dotr_board_ai_result();
}
