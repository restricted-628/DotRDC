#include "common.h"
static volatile unsigned cases, failures;
static u8 field[7][7], unit[7][7], record;
static int movement,virus,side_seen,id_seen;
static const s32 cards[] = {0x111,0x1e,0xb,0,0x112};
static int trap_kind;
s32 Ta_IsTrapBInDecideOperation2(s32 s,s32 id,s32 def,u8 view) {
    failures+=s!=1 || id!=9 || def!=0 || view!=2; return 0;
}
s32 Chk_TrapA(s32 s,s32 id,s32 x,s32 y,s32 *words,s32 mask) {
    failures+=s!=1 || id!=9 || x!=2 || y!=3 || mask!=(3<<16);
    for (int i=0;i<4;++i) failures+=words[i]!=-1;
    words[0]=trap_kind; return 1;
}
s32 Ta_SearchUncTypeNaturalEffectUserNum(s32 key) {(void)key;return 0;}
s32 Ta_IsUnitControl(s32 s,s32 id) {(void)s;(void)id;return 0;}
s32 Ta_IsActiveTrapB(s32 s,s32 key) {(void)s;(void)key;return -1;}
s32 SzDuel_GetUnitStatus(s32 s,s32 id,s32 flag) {(void)s;(void)id;(void)flag;return 0;}
s32 SzDuel_GetUnitCardNo(s32 side,s32 id) {
    side_seen=side; id_seen=id; return cards[id];
}
s32 duelistControllerDefault(s32 cursor, void *ctl) {
    failures+=ctl!=&record; return 0x800 | cursor;
}
s32 GetMoveRange(s32 info,s32 x,s32 z) { (void)info;(void)x;(void)z;return movement; }
s32 SzDuel_GetField(s32 x,s32 z) { return field[z][x]; }
s32 SzDuel_GetMapUnit(s32 x,s32 z) { return unit[z][x]!=0; }
s32 SzDuel_GetMapUnitID(s32 x,s32 z) { return unit[z][x]; }
s32 Ta_IsVirus_Chk3(void *p,s32 x,s32 z) { (void)x;(void)z; failures+=p!=&record;return virus; }
s32 SzDuel_GetUnitLoc(s32 s,s32 id) {side_seen=s;id_seen=id;return 0x302;}
s32 SzDuel_GetUnitSpellCount(s32 s) {return 5+s;}
s32 SzDuel_GetUnitMonsterCount(s32 s) {return 10+s;}
__attribute__((noinline)) int dotr_ai_result(void) {return failures!=0;}
int main(void) {
    u8 tasks[16*22+1],out[22],expected[22];
    u16 goal=7;
    const int kinds[]={113,44,45,46,99}, reactions[]={1,2,1,1,0};
    for (int i=0;i<5;++i) {
        trap_kind=kinds[i];
        failures+=TaLogic_GetActionReaction(1,9,3,7,0,0x102)!=reactions[i];
        ++cases;
    }
    for (int i=0;i<5;++i) {
        failures+=TaLogic013_IsUnitInvader(i&1,i)!=(i<3);
        failures+=side_seen!=(i&1) || id_seen!=i;
        ++cases;
        failures+=duelistController16(i,&record)!=(0x800|i);
        ++cases;
    }
    for (int i=0;i<22;++i) {
        u16 id=0x100+i;
        __builtin_memcpy(tasks+1+16*i,&id,2);
    }
    for (int i=0;i<22;++i) {
        failures+=TaLogic_GetActionUnitFromOwnerID(tasks+1,0x100+i)!=i;
        __builtin_memset(out,0xa5,sizeof(out));
        __builtin_memcpy(expected,out,sizeof(out));
        expected[1]=i;expected[2]=1;expected[3]=6;expected[5]=2;expected[6]=3;expected[17]=2;
        TaLogic_GetMinimumTask_DoNone(tasks+1+16*i,0,out+1);
        failures+=side_seen!=1 || id_seen!=i || __builtin_memcmp(expected,out,sizeof(out))!=0;
        ++cases;
    }
    failures+=TaLogic_GetActionUnitFromOwnerID(tasks+1,-1)!=-1; ++cases;
    for(int side=0;side<2;++side) for(int is_spell=0;is_spell<2;++is_spell) {
        failures+=TaLogic_GetUnitNum(side,is_spell)!=(is_spell?5:10)+side;
        ++cases;
    }
    /* Diagonal move: either intermediate square can work, but the shared
     * destination must be legal too. Exercise all three squares against
     * plain, sea, virus, same-owner and different-owner occupants. */
    for (int mode=0;mode<8;++mode) for(int n=0;n<125;++n) {
        int clear[3],digits=n;
        movement=mode&1?16:0;virus=(mode>>1)&1;
        for (int i=0;i<3;++i) {
            int x=i==1?2:3,z=i==0?2:3,k=digits%5; digits/=5;
            field[z][x]=k==1?8:k==2?9:0;
            unit[z][x]=k==3?7:k==4?12:0;
            clear[i]=k==0 || (k==1 && movement) || (k==2 && !virus) || k==3;
        }
        int valid=(mode&4)!=0;
        failures+=TaLogic_IsPassRoot2(valid?(s32)&record:0,2,2,3,3,(s32)&goal)
                    !=(valid && clear[2] && (clear[0]||clear[1]));
        ++cases;
    }
    for (int d=0;d<4;++d) {
        __builtin_memset(field,0,sizeof(field));__builtin_memset(unit,0,sizeof(unit));
        failures+=TaLogic_IsPassRoot2((s32)&record,2,2,2+d,2,(s32)&goal)!=(d<=2);
        ++cases;
    }
    return dotr_ai_result();
}
