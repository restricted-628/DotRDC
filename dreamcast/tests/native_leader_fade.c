/* Drive both opening leaders through the original unit request and read
 * back the live scene filters, independent of the PVR test doubles. */
#include "common.h"
#include "dreamcast/duel_unit_draw.h"

s64 SzGame_GetMode(s32 which) { return 1; }
s32 func_001A23B0(f32 value) { return (s32)value; }

int leader_fade_filters(dotr_duel_unit_filter_t out[16]) {
    static _Alignas(16) u8 records[2][0x220];
    MapInfo cell = {0};
    Unit leader = {.ctlModeM=7, .ctlGoalM=128};
    leader.SomeStatusBitfield.nCtlFlipM = 1;
    for(int side=0; side<2; ++side) {
        Unit u = leader;
        u.team = side;
        u.modelId = 30+side;
        Obj_0031ABB0 *saved = modelSlots[u.modelId];
        modelSlots[u.modelId] = (void *)records[side];
        __builtin_memset(records[side]+0x12c,128,4);
        SzModel_SetFilter(u.modelId,1,NULL);
        int ok = 1;
        for(int i=0; i<16; ++i) {
            lSzDuel_DoUnitRequest(&cell,(int)&u);
            dotr_duel_unit_filter_t filter;
            if(!dotr_szmodel_capture_unit_filter(u.modelId,&filter) ||
               filter.composite_rgba[3]!=8*(i+1) || filter.overlay_raw_alpha ||
               (side && __builtin_memcmp(&filter,out+i,sizeof filter))) {
                ok = 0;
                break;
            }
            out[i] = filter;
        }
        modelSlots[u.modelId] = saved;
        if(!ok) return 0;
    }
    return 1;
}
