/* Exercise the linked game lookups; the independent host reader checks the
 * complete output against the owner's original executable. */
#include "common.h"

typedef struct {
    u16 toon, count, guard0, ids[12], guard1;
} EquipResult;
_Static_assert(sizeof(EquipResult) == 32, "equip witness layout");
static EquipResult equip_results[0x2ab];
static u32 fusion_results[5][4];
static const u16 rows[4] = {0, 1, 0x33d6, 0x67ab};
static s32 effects[49][4];
typedef struct { u8 *rect,*pattern,*records; u32 count; } Face;
extern Face *faceSetIndex[];
static _Alignas(8) u8 portrait[2048][8];
static s32 used;

__attribute__((noinline)) int card_rules_result(void) { return 0; }

int main(void) {
    for (int i=0; i<49; ++i) {
        int id=0x2f0+i;
        effects[i][0]=TaEnc_GetEncID(id);
        effects[i][1]=TaEnc_GetEncScore(id);
        effects[i][2]=TaEnc_IsEncDo(id);
        effects[i][3]=TaEnc_IsActReflexEnc(id);
    }
    for (int f=0; f<22; ++f) {
        Face *p=faceSetIndex[f];
        int n=((u32)p->pattern-(u32)p->rect)/8;
        if (n>32 || p->count>4 || used+n>2048) return 1;
        for (int i=0; i<n; ++i) ShAnime_GetPartsRect(f,i,portrait[used++]);
        for (int i=0; i<(int)p->count; ++i) {
            if (used==2048) return 1;
            u8 *pattern=portrait[used++];
            ShAnime_GetPatInfo(f,i,pattern);
            for (int s=0; s<pattern[0]; ++s) {
                if (used==2048) return 1;
                u8 *fix=portrait[used++];
                ShAnime_GetFixInfo(f,i,s,fix);
                /* ShFace_DrawOne only follows byte 6 as a frame index
                   for animated parts; on static parts it is not a link. */
                int length=fix[4]|(fix[5]<<8);
                if ((fix[1]&0x80) && length) {
                    if (used+length>2048) return 1;
                    for (int t=0; t<length; ++t)
                        ShAnime_GetAnmDat(f,i,s,t,portrait[used++]);
                }
            }
        }
    }
    for (int i=0; i<0x2ab; ++i) {
        EquipResult *r = &equip_results[i];
        r->toon = Ta_GetToonAgreement(i);
        r->guard0 = r->guard1 = 0xa55a;
        for (int j=0; j<12; ++j) r->ids[j] = 0xffff;
        r->count = TaEnc_GetEnchantLst(i,r->ids);
    }
    for (int i=0; i<5; ++i) {
        u32 key = i<4 ? fusionTable[rows[i]] : 0xfffff; /* missing pair */
        int a = key & 1023, b = (key >> 10) & 1023;
        fusion_results[i][0] = a;
        fusion_results[i][1] = b;
        fusion_results[i][2] = Fusion(a,b);
        fusion_results[i][3] = Fusion(b,a);
    }
    return card_rules_result();
}
