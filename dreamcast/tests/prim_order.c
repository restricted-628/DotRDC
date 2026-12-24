/* SH-4 instruction-simulator check of the real frame ordering table and binder.
   Packet memory is the fixture's only fake resource; no geometry/packet stubs. */
#include "common.h"

typedef struct { u16 qwc, mark; void *next; } slot;
typedef struct { slot *table; u8 *start, *head; s32 depth; } context;
_Static_assert(sizeof(slot)==8 && sizeof(context)==16, "retail OT ABI");
extern const u8 registers[] __asm__("_gsRegisterSets");
static _Alignas(16) u8 packet[2][1024];
/* The reference cursor belongs to this packet fixture, not the PVR display. */
static s32 cursor;
s32 RhBase_GetVifPacketArea(void) { return cursor; }
void RhBase_SetVifPacketArea(s32 next) { cursor=next; }
static struct { u16 count, flags; u32 pad; u64 regs, data; } prim = {1, 0, 0, 1, 0x11223344};
static volatile unsigned checks, failures, first_bad;
static void check(int ok) {
    ++checks; if (!ok) { if (!failures) first_bad=checks; ++failures; }
}
static u8 *next(const u8 *p) { return *(u8 * const *)(p+4); }
static u8 *sort(int z) {
    u8 *p=(u8 *)RhBase_GetVifPacketArea();
    ExSortPrim(&prim, (s32)ExGetMyOT(), z);
    check(RhBase_GetVifPacketArea()==(s32)(p+80) && *(u16 *)p==4);
    return p;
}
__attribute__((noinline)) int prim_order_result(void) { return failures != 0; }
int main(void) {
    context *ot=(void *)ExGetMyOT();
    slot *first_table=0;
    check((void *)ot==mainDrawList);
    RhGeom_Init();
    for (int frame=0;frame!=2;++frame) {
        u8 *base=packet[frame];
        RhBase_SetVifPacketArea((s32)base);
        ExInitPrim();
        check(RhGeom_Related==1 && ot->depth==12);
        check((u32)ot->table!=0x01e08000 && !((u32)ot->table & 15));
        check(ot->start==base && ot->head==base+256);
        check(*(u16 *)base==15 && base[3]==0x10 && *(u32 *)(base+8)==0x11000000);
        check(*(u32 *)(base+12)==0x5100000f && *(u64 *)(base+16)==0x100000000000800eULL);
        for (int i=0;i!=224;++i) check(base[32+i]==registers[i]);
        check(RhBase_GetVifPacketArea()==(s32)(base+272) && ot->head[3]==0x10);
        for (int i=0;i!=4096;++i) {
            slot *s=ot->table+i;
            check(s->qwc==0 && s->mark==7 && s->next==(i ? s-1 : (slot *)-1));
        }
        if (!frame) {
            first_table=ot->table;
            /* Submit low first. Binding must put high depth first, with the
               newer of two primitives from the high slot preceding the older. */
            u8 *low=sort(5), *high=sort(2048), *high2=sort(2048);
            check(ot->table[5].next==low && ot->table[2048].next==high2);
            ExTermPrim(); /* genuine bind and matching matrix pop */
            check(ot->head[3]==0x20 && next(ot->head)==high2);
            check(high2[3]==0x20 && next(high2)==high);
            check(high[3]==0x20 && next(high)==low);
            check(low[3]==0x20 && next(low)==(u8 *)RhBase_GetVifPacketArea());
        } else {
            check(ot->table==first_table);
            ExBindPrim(ot);
            check(ot->head[3]==0x10 && next(ot->head)==0);
            RhGeom_PopMatrix();
        }
        check(RhGeom_Related==0);
    }
    /* Check the actual wrapper, frame texture binder and sort, not merely the
       return value of ExGetAlphaVal. The fixed blend factor is in bits 32..39. */
    const u64 words[4] = {0x8000000044ULL, 0x8000000048ULL,
                          0x8000000042ULL, 0x8000000084ULL};
    u8 tint[4] = {1, 2, 3, 4};
    for (int mode = 0; mode < 4; ++mode) {
        RhBase_SetVifPacketArea((s32)packet[0]);
        ExInitPrim();
        u64 *p = (u64 *)RhBase_GetVifPacketArea();
        ExSortDispBlur((s32)ot, 0, 1, ExGetAlphaVal(mode), mode ? (s32)tint : 0);
        check(p[8] == words[mode] && p[9] == 0x42);
        check((u32)p[14] == (mode ? 0x04010203u : 0x40808080u) && p[15] == 1);
        check(ot->table[0].next == p && RhBase_GetVifPacketArea() > (s32)p);
        ExTermPrim();
    }
    return prim_order_result();
}
