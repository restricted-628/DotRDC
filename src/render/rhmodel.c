/* Relocate validated model sections once on load. Animation and transforms
 * use the native pose, motion and placement modules. */
#include "common.h"

s32 RhModel_BindAddress(void *model) {
    s32 *sections;
    s32 i;
    u32 *entries;
    u32 value;
    u32 *target;
    u8 *resolved;

    sections = (s32 *)((u8 *)model + 0x10);
    entries = (u32 *)((u8 *)model + *(s32 *)((u8 *)model + 0x50));
    for (i = 0; entries[i] != 0xFFFFFFFF; i++) {
        value = entries[i];
        switch (value & 0xF0000000) {
        case 0x20000000:
            target = (u32 *)((u8 *)model + sections[2] + (value & 0x0FFFFFFF));
            break;
        case 0x30000000:
            target = (u32 *)((u8 *)model + sections[4] + (value & 0x0FFFFFFF));
            break;
        case 0x40000000:
            target = (u32 *)((u8 *)model + sections[6] + (value & 0x0FFFFFFF));
            break;
        case 0x50000000:
            target = (u32 *)((u8 *)model + sections[8] + (value & 0x0FFFFFFF));
            break;
        default:
            continue;
        }
        value = *target;
        switch (value & 0xF0000000) {
        case 0x20000000:
            resolved = (u8 *)model + sections[2] + (value & 0x0FFFFFFF);
            break;
        case 0x30000000:
            resolved = (u8 *)model + sections[4] + (value & 0x0FFFFFFF);
            break;
        case 0x40000000:
            resolved = (u8 *)model + sections[6] + (value & 0x0FFFFFFF);
            break;
        case 0x50000000:
            resolved = (u8 *)model + sections[8] + (value & 0x0FFFFFFF);
            break;
        default:
            continue;
        }
        *target = (u32)resolved;
    }
    return 1;
}
