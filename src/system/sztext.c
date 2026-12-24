/* Text and texture files (SzText_*). */

#include "common.h"

#ifdef DOTR_NATIVE_TEXTURES
/* Native scenes own all disc textures. Only the eight borrowed category-5
 * battle/summon entries (IDs 0..7) still use this request interface. */
#define SZTEXT_SLOT_COUNT 8
#else
#define SZTEXT_SLOT_COUNT 0x400
#endif

#ifdef DOTR_DREAMCAST
#include "dreamcast/campaign_opening_mode.h"
#include "dreamcast/gallery_legacy.h"
#include "render/rh2_span.h"
#include "dreamcast/file_disc.h"
#include "dreamcast/starter_legacy.h"
#include "dreamcast/title_legacy.h"
#include <stdbool.h>
#define __errno dotr_newlib_errno_declaration
#include <errno.h>
#undef __errno

#ifndef DOTR_NATIVE_TEXTURES
static void tag_gallery_parent(s32 id);
#endif

/* All three retail labels refer to one array of 12-byte records.
 * Keep the port's asynchronous state outside those records: cached and
 * uncached Dreamcast pointers both legitimately have bit 31 set. */
static _Alignas(16) u8 item_storage[SZTEXT_SLOT_COUNT * 12];
#ifndef DOTR_NATIVE_TEXTURES
static u8 item_pending[SZTEXT_SLOT_COUNT];
/* A child can outlive the category-zero registry slot. Keep the allocation
 * identity independent of that slot; zero refs makes the backing reusable. */
static struct {
    s32 data;
    u16 refs;
    u16 owned : 1;
    u16 gallery : 1;
} pack_backing[1024];
static u16 item_pack[1024]; /* backing index + 1, zero for ordinary items */
#define MERGE_DEST(ee) 0 /* file queue allocates native storage */
#endif
static s16 palette_state[3];
#define clutState palette_state[0]
#define D_00322992 ((u16 *)palette_state)[1]
#define D_00322994 palette_state[2]
#define ITEM_VIEW(T) ((T *)(void *)item_storage)
#define DECLARE_ITEM_VIEW(T) _Static_assert(sizeof(T)==12,"texture slot stride"); T *const textureItems_3=ITEM_VIEW(T)
#ifdef DOTR_NATIVE_TEXTURES
#define ITEM_READY(entry, word) 1 /* registered by value, no file callbacks */
#else
static u8 *pending_for(const void *entry) {
    return item_pending+((const u8 *)entry-item_storage)/12;
}
#define ITEM_READY(entry, word) (!*pending_for(entry))
#endif
#else
#define MERGE_DEST(ee) (ee)
#define DECLARE_ITEM_VIEW(T) extern T textureItems_3[]
#define ITEM_READY(entry, word) (!((word) & 0x80000000))
#endif

typedef struct Record_002007D0 {
    s32 value0;
    s32 value4;
    s8 flag0 : 1;
    s8 flag1 : 1;
    s8 flag2 : 1;
    s16 index : 13;
    s16 valueA;
} Record_002007D0;

#ifndef DOTR_DREAMCAST
extern struct Entry_002008A0 textureItems[]; /* original: gSzText_aItem */
#endif

/* Clears the texture item table. */
void SzText_Init(void) {
    Record_002007D0 *record;
    s32 i;

#ifdef DOTR_DREAMCAST
    _Static_assert(sizeof(*record)==12,"texture slot stride");
#ifndef DOTR_NATIVE_TEXTURES
    for (i=0;i<SZTEXT_SLOT_COUNT;i++) if (item_pending[i]) return;
    __builtin_memset(item_pending,0,sizeof(item_pending));
#endif
    SzText_Free(-1,-1);
    record=ITEM_VIEW(Record_002007D0);
#else
    record = (Record_002007D0 *)textureItems;
#endif
    RhMem_FillMemory((s8 *)&clutState, 0, 6);
    i = 0;
    do {
        record->value0 = 0;
        record->value4 = 0;
        record->flag0 = 0;
        record->flag1 = 0;
        record->flag2 = 0;
        record->index = record->valueA = -1;
        record++;
        i++;
    } while (i < SZTEXT_SLOT_COUNT);
}

typedef struct Entry_002008A0 {
    s32 occupied;
    s32 unknown;
    s16 flags : 3;
    s16 category : 13;
    s16 id;
} Entry_002008A0;

#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(Entry_002008A0)==12,"texture slot stride");
#define textureItems ITEM_VIEW(Entry_002008A0)
#else
extern Entry_002008A0 textureItems[]; /* original: gSzText_aItem */
#endif

/* Texture item `id` of category `category` (0..9), loaded or not, or NULL. */
void *SzText_GetItem(s32 category, s32 id) {
    Entry_002008A0 *entry;
    s32 i;

    entry = textureItems;
    if ((category < 0) || (category >= 10)) {
        return NULL;
    }
    if (id < 0) {
        return NULL;
    }
    i = 0;
    do {
        if (entry->occupied && (entry->category == category) && (entry->id == id)) {
            return entry;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return NULL;
}

/* A texture item by category and id. */
static inline Entry_002008A0 *find_00200930(s32 arg0, s32 arg1) {
    Entry_002008A0 *entry;
    s32 i;

    entry = textureItems;
    if ((arg0 < 0) || (arg0 >= 10)) {
        return NULL;
    }
    if (arg1 < 0) {
        return NULL;
    }
    i = 0;
    do {
        if (entry->occupied && (entry->category == arg0) && (entry->id == arg1)) {
            return entry;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return NULL;
}

/* Texture item `id` of category `category` if it has finished loading, or NULL. */
void *SzText_GetReadyItem(s32 category, s32 id) {
    Entry_002008A0 *entry = find_00200930(category, id);

    if (entry != NULL && ITEM_READY(entry, entry->occupied)) {
        return entry;
    }
    return NULL;
}

typedef struct Slot_002009E0 {
    void *ptr;
    s32 x4;
    s16 lo : 3;
    s16 cat : 13;
    s16 type;
} Slot_002009E0;

#ifdef DOTR_DREAMCAST
_Static_assert(sizeof(Slot_002009E0)==12,"texture slot stride");
#define textureItems_2 ITEM_VIEW(Slot_002009E0)
#else
extern Slot_002009E0 textureItems_2[0x400]; /* original: gSzText_aItem */
#endif
extern char D_002D074B[];
extern char D_002D0750[];
extern char *gSzText_apchMerge;
extern char *D_00293CD4;
extern char *D_00293CD8;
extern char *D_00293CDC;
extern char *D_00293CE0;
extern char *D_00293CE4;
extern char *D_00293CE8;
extern char *D_00293CEC;
extern char *D_00293CF0;
extern char *D_00293CF4;
extern s32 anOfs_TEXETC;
extern s32 D_00293CC4;
extern s32 D_00293CC8;
extern s32 D_00293CCC;

/* A texture item by category and type. */
static inline Slot_002009E0 *find_002009E0(s32 cat, s32 type) {
    Slot_002009E0 *p;
    s32 i;

    p = textureItems_2;
    if (type < 0) {
        return NULL;
    }
    for (i = 0; i < SZTEXT_SLOT_COUNT; i++, p++) {
        if (p->ptr != NULL && p->cat == cat && p->type == type) {
            return p;
        }
    }
    return NULL;
}

#ifdef DOTR_DREAMCAST
static void prepare_gallery_context(int legacy) {
    for(s32 i = 0; i < 20; ++i)
        SzModel_Preset(i, -1, 999);
    for(s32 i = 1; i < 11; ++i) {
        SzDuel_DelUnit(0, i);
        SzDuel_DelUnit(1, i);
    }
    for(s32 i = 20; i < 30; ++i)
        SzModel_Preset(i, -1, 999);
    for(s32 i = 32; i < 84; ++i)
        SzModel_Preset(i, -1, 999);

#ifndef DOTR_NATIVE_TEXTURES
    SzText_Free(0, 1);
    SzText_Free(0, 5);
    SzText_Free(0, 6);
    if(legacy)
        SzText_Free(1, -1);
    SzText_Free(7, -1);
    SzText_Free(8, -1);
#endif
}

/* Set 14 resets the incoming model slots before TkCamp_Init books the
 * stones. Never repeat this on a texture retirement retry. */
void dotr_text_prepare_native_opening(void) {
    for(s32 i = 0; i < 20; ++i)
        SzModel_Preset(i, -1, 999);
    for(s32 i = 32; i < 34; ++i)
        SzModel_Preset(i, -1, 999);
    for(s32 i = 74; i < 84; ++i)
        SzModel_Preset(i, -1, 999);
}

#ifndef DOTR_NATIVE_TEXTURES
static void clear_starter_textures(void) {
    SzText_Free(0, 0);
    SzText_Free(0, 1);
    SzText_Free(1, -1);
}

static void clear_title_textures(void) {
    SzText_Free(0, 7);
    SzText_Free(0, 8);
    SzText_Free(0, 9);
    SzText_Free(9, -1);
}
#endif
#endif

#ifndef DOTR_NATIVE_TEXTURES
/* Loads the merged texture set `set` for game mode `mode` (card pictures of both decks, portraits, windows),
   unless already loaded. */
s32 SzText_LoadMerge(s32 set, s32 mode) {
#ifdef DOTR_DREAMCAST
    char *name;
#define MERGE_PATH(archive, retail_name) (name = "DATA/" archive ".MRG")
#else
    char name[0x80];
#define MERGE_PATH(archive, retail_name) func_0019B648(name, D_002D0750, dir, retail_name)
#endif
    u16 ids[41];
    u16 list[17];
#ifndef DOTR_DREAMCAST
    u8 *dir;
#endif
    s32 result;
    s32 i;
    s32 j;
    s32 idx;
    s32 base;
    s32 n;
    s32 count;
    s32 id;
    s32 got;
    s32 sector;
    s32 pos;
    s32 size;
    s32 k;
    s32 len;
    s32 off;
    u16 t;

#ifndef DOTR_DREAMCAST
    dir = SzFile_GetEnv((s32)D_002D074B);
#endif
    result = 0;
    if (set < 0 || set >= 18) {
        return 0;
    }
    switch (set) {
    case 0:
        MERGE_PATH("PICTURE", gSzText_apchMerge);
        if (find_002009E0(0, 0) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 1) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 5) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 6) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
#ifdef DOTR_DREAMCAST
        prepare_gallery_context(1);
#else
        for (i = 0; i < 5; i++) {
            SzModel_Preset(i, -1, 999);
        }
        for (i = 0; i < 2; i++) {
            SzModel_Preset(i + 5, -1, 999);
        }
        for (i = 0; i < 1; i++) {
            SzModel_Preset(i + 7, -1, 999);
        }
        for (i = 0; i < 12; i++) {
            SzModel_Preset(i + 8, -1, 999);
        }
        for (i = 1; i < 11; i++) {
            SzDuel_DelUnit(0, i);
            SzDuel_DelUnit(1, i);
        }
        for (i = 0; i < 10; i++) {
            SzModel_Preset(i + 0x14, -1, 999);
        }
        for (i = 0; i < 2; i++) {
            SzModel_Preset(i + 0x20, -1, 999);
        }
        for (i = 0; i < 40; i++) {
            SzModel_Preset(i + 0x22, -1, 999);
        }
        for (i = 0; i < 10; i++) {
            SzModel_Preset(i + 0x4A, -1, 999);
        }
        SzText_Free(0, 1);
        SzText_Free(0, 5);
        SzText_Free(0, 6);
        SzText_Free(1, -1);
        SzText_Free(7, -1);
        SzText_Free(8, -1);
#endif
        {
            s32 SZ0;
            s32 CNT0;
            s32 SEC0;
            s32 POS0;
            s32 ID0;
            s32 K0;

            for (K0 = 0, SEC0 = 0, POS0 = 0, ID0 = 0; K0 <= 8; K0++, SEC0 += 0x1A9640, POS0 += 0x1C2000, ID0 += 0x10) {
                if (K0 < 8) {
                    CNT0 = 100;
                } else {
                    CNT0 = 71;
                }
                SZ0 = CNT0 * 0x4800;
                SzText_Free(0, ID0);
#ifdef DOTR_DREAMCAST
                s32 queued = SzText_LoadFileEx(0, ID0, name, 0, SZ0, POS0, SZ0);
                if(queued)
                    tag_gallery_parent(ID0);
                result |= queued;
#else
                result |= SzText_LoadFileEx(0, ID0, name, MERGE_DEST((s32)((s64)SEC0 + 0xB1B000)), SZ0, POS0, SZ0);
#endif
            }
        }
        break;
    case 1:
        MERGE_PATH("PICPACK", D_00293CD4);
        if (find_002009E0(0, 1) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 0) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 5) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 6) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 0);
        SzText_Free(0, 1);
        SzText_Free(0, 5);
        SzText_Free(0, 6);
        SzText_Free(1, -1);
        SzText_Free(7, -1);
        SzText_Free(8, -1);
        result = SzText_LoadFileEx(0, 1, name, MERGE_DEST(0xB1B000), -1, 0, -1);
        break;
    case 2:
    case 3:
        idx = set - 2;
        got = SzData_GetLeader(idx, SzData_GetCurrentDeck(idx));
        base = idx * 41 + 0xDF;
        MERGE_PATH("PICTURE", gSzText_apchMerge);
        ids[40] = got;
        for (i = 0; i < 40; i++) {
            ids[i] = SzDuel_InqDeck(idx, i);
        }
        for (i = 0; i < 41; i++) {
            for (j = i + 1; j < 41; j++) {
                if (ids[i] > ids[j]) {
                    t = ids[i];
                    ids[i] = ids[j];
                    ids[j] = t;
                }
            }
        }
        for (i = 0; i < 41; base++, i++) {
            id = ids[i];
            if (id != 999) {
                id = SzData_ExchSpecial(idx, id);
            }
            if (find_002009E0(1, id) == NULL) {
                result |= SzText_LoadFileEx(1, id, name, MERGE_DEST((s32)((s64)(base * 0x4410) + 0xB1B000)), 0x4800, id * 0x4800, 0x4800);
            }
        }
        break;
    case 10:
        n = 0;
        MERGE_PATH("PICTURE", gSzText_apchMerge);
        for (i = 0; i < 17; i++) {
            list[i] = SzData_GetConstDeck(i, 0);
        }
        for (i = 0; i < 17; i++) {
            for (j = i + 1; j < 17; j++) {
                if (list[i] > list[j]) {
                    t = list[i];
                    list[i] = list[j];
                    list[j] = t;
                }
            }
        }
#ifdef DOTR_DREAMCAST
        clear_starter_textures();
#else
        SzText_Free(0, 0);
        SzText_Free(0, 1);
        SzText_Free(1, -1);
#endif
        for (i = 0; i < 17; n++, i++) {
            id = list[i];
            if (find_002009E0(1, id) == NULL) {
                result |= SzText_LoadFileEx(1, id, name, MERGE_DEST((s32)((s64)(n * 0x4410) + 0xB1B000)), 0x4800, id * 0x4800, 0x4800);
            }
        }
        break;
    case 4:
        result = SzText_LoadMerge(5, mode);
        result |= SzText_LoadMerge(6, mode);
        break;
    case 5:
    case 6:
        idx = set - 5;
        got = SzData_GetLeader(idx, SzData_GetCurrentDeck(idx));
        MERGE_PATH("PICMINI", D_00293CD8);
        if (find_002009E0(2, idx) == NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(2, idx);
        if (got == 999) {
            break;
        }
        id = SzData_ExchSpecial(idx, got);
        pos = idx << 12;
        sector = got << 12;
        if (id != got) {
            sector = (id - 0xAB) << 12;
        }
        result = SzText_LoadFileEx(2, idx, name, MERGE_DEST((s32)((s64)pos + 0xB19000)), 0x1000, sector, 0x1000);
        break;
    case 7:
        result = SzText_LoadMerge(8, mode);
        result |= SzText_LoadMerge(9, mode);
        break;
    case 8:
    case 9:
        {
            s32 ID8;
            s32 I8;
            s32 IDX8;
            s32 GOT8;
            s32 POS8;
            s32 SEC8;
            s32 K8;

            IDX8 = set - 8;
            MERGE_PATH("PICMINI", D_00293CD8);
            SzText_Free(0, 7);
            SzText_Free(0, 8);
            SzText_Free(0, 9);
            SzText_Free(9, -1);
            for (I8 = 0; I8 < 3; I8++) {
                GOT8 = SzData_GetLeader(IDX8, I8);
                ID8 = SzData_ExchSpecial(IDX8, GOT8);
                K8 = I8 + (IDX8 ? 20 : 10);
                POS8 = (IDX8 * 3 + I8) << 12;
                SEC8 = GOT8 << 12;
                if (ID8 != GOT8) {
                    SEC8 = (ID8 - 0xAB) << 12;
                }
                SzText_Free(2, K8);
                result = SzText_LoadFileEx(2, K8, name, MERGE_DEST((s32)((s64)POS8 + 0xA75000)), 0x1000, SEC8, 0x1000);
            }
        }
        break;
    case 11:
        MERGE_PATH("TEXSYS", D_00293CDC);
        if (find_002009E0(0, 3) == NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 3);
        SzText_Free(3, -1);
        result = SzText_LoadFileEx(0, 3, name, MERGE_DEST(0x912000), 0x11E800, 0, -1);
        break;
    case 12:
        MERGE_PATH("TEXEFF", D_00293CE0);
        if (find_002009E0(0, 4) == NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 4);
        SzText_Free(4, -1);
        result = SzText_LoadFileEx(0, 4, name, MERGE_DEST(0xA30800), 0x44800, 0, -1);
        break;
    case 13:
        MERGE_PATH("TEXANM", D_00293CE4);
        if (find_002009E0(0, 5) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 0) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 1) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 0);
        SzText_Free(0, 1);
        SzText_Free(0, 5);
        SzText_Free(1, -1);
        SzText_Free(7, -1);
        result = SzText_LoadFileEx(0, 5, name, MERGE_DEST(0xB63540), 0x16A800, 0, -1);
        break;
    case 14:
        MERGE_PATH("TEXEVE", D_00293CE8);
        if (find_002009E0(0, 6) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 0) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 1) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
#ifdef DOTR_DREAMCAST
        dotr_text_prepare_native_opening();
#else
        for (i = 0; i < 5; i++) {
            SzModel_Preset(i, -1, 999);
        }
        for (i = 0; i < 2; i++) {
            SzModel_Preset(i + 5, -1, 999);
        }
        for (i = 0; i < 1; i++) {
            SzModel_Preset(i + 7, -1, 999);
        }
        for (i = 0; i < 12; i++) {
            SzModel_Preset(i + 8, -1, 999);
        }
        for (i = 0; i < 2; i++) {
            SzModel_Preset(i + 0x20, -1, 999);
        }
        for (i = 0; i < 10; i++) {
            SzModel_Preset(i + 0x4A, -1, 999);
        }
#endif
        SzText_Free(0, 0);
        SzText_Free(0, 1);
        SzText_Free(0, 6);
        SzText_Free(1, -1);
        SzText_Free(8, -1);
        result = SzText_LoadFileEx(0, 6, name, MERGE_DEST(0xCCDD40), 0x47F000, 0, -1);
        break;
    case 15:
        off = anOfs_TEXETC;
        len = D_00293CC4 - off;
        MERGE_PATH("TEXETC", D_00293CEC);
        if (find_002009E0(0, 7) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 8) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 9) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
#ifdef DOTR_DREAMCAST
        clear_title_textures();
#else
        SzText_Free(0, 7);
        SzText_Free(0, 8);
        SzText_Free(0, 9);
        SzText_Free(9, -1);
#endif
        result = SzText_LoadFileEx(0, 7, name, MERGE_DEST(0xA75000), len, off, len);
        break;
    case 16:
        off = D_00293CC4;
        len = D_00293CC8 - off;
        MERGE_PATH("TEXETC", D_00293CF0);
        if (find_002009E0(0, 8) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 7) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 9) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 8);
        SzText_Free(0, 7);
        SzText_Free(0, 9);
        SzText_Free(9, -1);
        result = SzText_LoadFileEx(0, 8, name, MERGE_DEST(0xA75000), len, off, len);
        break;
    case 17:
        off = D_00293CC8;
        len = D_00293CCC - off;
        MERGE_PATH("TEXETC", D_00293CF4);
        if (find_002009E0(0, 9) == NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 7) != NULL) {
            mode = 1;
        }
        if (find_002009E0(0, 8) != NULL) {
            mode = 1;
        }
        if (mode == 0) {
            return 1;
        }
        SzText_Free(0, 9);
        SzText_Free(0, 7);
        SzText_Free(0, 8);
        SzText_Free(9, -1);
        result = SzText_LoadFileEx(0, 9, name, MERGE_DEST(0xA75000), len, off, len);
        break;
    }
    return result;
}

#undef MERGE_PATH

typedef struct Entry_00202220 {
    s32 state;
    char *name;
    s8 flag0 : 1;
    s8 flag1 : 1;
    s8 flag2 : 1;
    s16 group : 13;
    s16 index;
} Entry_00202220;

extern s8 D_002BD0C1[];
extern char D_002D0760[];

/* A texture item by group and index. */
static inline Entry_00202220 *find_00202220(s32 group, s32 index) {
    DECLARE_ITEM_VIEW(Entry_00202220);
    Entry_00202220 *entry = textureItems_3;
    s32 i;

    if (group < 0 || group >= 10) {
        return NULL;
    }
    if (index < 0) {
        return NULL;
    }
    i = 0;
    do {
        if (entry->state != 0 && entry->group == group && entry->index == index) {
            return entry;
        }
        i++;
        entry++;
    } while (i < 1024);
    return NULL;
}

#ifdef DOTR_DREAMCAST
static void tag_gallery_parent(s32 id) {
    /* A successful admission has published the parent as pending. */
    Entry_00202220 *entry = find_00202220(0, id);
    entry->flag1 = -1;
}
#endif

/* A free texture item record, or NULL. */
static inline Entry_00202220 *empty_00202220(void) {
    DECLARE_ITEM_VIEW(Entry_00202220);
    Entry_00202220 *entry = textureItems_3;
    s32 i = 0;

    do {
        if (entry->state == 0) {
            return entry;
        }
        i++;
        entry++;
    } while (i < 1024);
    return NULL;
}

/* Starts loading texture file `name` as item `id` of category `category` (0..9), into `address` if given (else
   allocated). */
s32 SzText_LoadFileEx(s32 category, s32 id, char *name, s32 address, s32 size, s32 offset, s32 length) {
    Entry_00202220 *entry;
#ifndef DOTR_DREAMCAST
    char path[128];
    extern s32 SzFile_ReadRequestParam();
    extern void func_0019B648();
#endif

    if (category < 0 || category >= 10) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
    if (find_00202220(category, id) != NULL) {
        return 0;
    }
    entry = empty_00202220();
    if (entry == NULL) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    if (!name || !*name || id>32767) return 0;
    char *label=SzMem_StrDup(name);
    if (!label) return 0;
    if (!dotr_file_queue_texture(name,category,(void *)address,size,offset,length,lSzText_LoadFileCB,entry)) {
        SzMem_Free((s32)label);
        return 0;
    }
    entry->name=label;
#else
    if ((D_002BD0C1[*(s8 *)name] & 3) && ((s8 *)name)[1] == ':') {
        func_0019BDD8(path, name);
    } else {
        func_0019B648(path, D_002D0760, SzFile_GetEnv((s32)D_002D074B), name);
    }
    if (SzFile_ReadRequestParam(category | 0x1000, 0, (s32)path, address, size, offset, length,
                     (s32)lSzText_LoadFileCB, entry) == 0) {
        return 0;
    }
    entry->name = SzMem_StrDup(name);
#endif
    entry->state = 0x80000000;
#ifdef DOTR_DREAMCAST
    *pending_for(entry)=1;
#endif
    entry->flag0 = 0;
    entry->flag1 = 0;
    entry->flag2 = (s8)(address != 0 ? 0 : 1);
    entry->group = (s16)category;
    entry->index = id;
    return 1;
}

typedef struct Track_002024D0 {
    s32 *data;
    s32 buffer;
    s16 low : 3;
    s16 count : 13;
    s16 mode;
    u16 *names;

} Track_002024D0;

typedef struct Stream_002024D0 {
    u8 pad0[8];
    s32 size : 31;
    s32 unk8 : 1;
    s32 unkC : 31;
    s32 owned : 1;
    u32 length : 31; /* actual transferred span, not allocation capacity */
    u32 sector : 1;
    s32 *data;
    u8 pad18[4];
    Track_002024D0 *track;
} Stream_002024D0;

#ifdef DOTR_DREAMCAST
static int bind_pack(Stream_002024D0 *s,Entry_00202220 *parent) {
    extern u16 D_002CE9FC[];
    static const u8 category[]={1,1,2,3,4,7,8,9,9,9};
    unsigned kind=parent->index&15, token=0, free_slots=0;
    if (kind>=sizeof(category) || !s->length || s->length>(u32)s->size) return 0;
    for (int i=0;i<1024;i++) {
        if (!ITEM_VIEW(Entry_00202220)[i].state) ++free_slots;
        if (!token && !pack_backing[i].refs) token=i+1;
    }
    if (!token) return 0;
    for (int apply=0;apply<=1;apply++) {
        unsigned left=s->length, row=0;
        u8 *block=(u8 *)s->data;
        while (left) {
            /* The last physical sector may contain nonzero mastering
               padding (PICPACK). A truncated RH2 header is not padding. */
            if (row && left<2048 && (left<4 || *(u32 *)block!=0x324852)) break;
            unsigned size=rh2_size((u32 *)block,left);
            unsigned step=kind==0 ? 0x4800 : kind==2 ? 0x1000 : size;
            if (!size || size>step || step>left || (kind==1 && row>=223)) return 0;
            unsigned id=kind==1 ? D_002CE9FC[row] :
                        kind==0 ? (parent->index>>4)*100+row : row;
            if (id>32767) return 0;
            int cat=category[kind];
            if (!apply) {
                Entry_00202220 *existing=find_00202220(cat,id);
                if (existing) {
                    if (*pending_for(existing)) return 0;
                } else if (!free_slots) return 0;
                else --free_slots;
            } else {
                rh2_bind_validated((u32 *)block);
                SzText_AddFile(cat,id,NULL,(s32)block);
                Entry_00202220 *child=find_00202220(cat,id);
                item_pack[child-ITEM_VIEW(Entry_00202220)]=token;
                ++pack_backing[token-1].refs;
            }
            block+=step; left-=step; ++row;
        }
        if (!apply) {
            pack_backing[token-1].data=(s32)s->data;
            pack_backing[token-1].owned=parent->flag2!=0;
            pack_backing[token-1].gallery=parent->flag1!=0;
            pack_backing[token-1].refs=1;
            item_pack[parent-ITEM_VIEW(Entry_00202220)]=token;
        }
    }
    return 1;
}
#endif

/* A texture file has loaded (`ok`): relocates its TIM2 pictures and marks the item ready. */
void lSzText_LoadFileCB(void *request, s32 ok) {
#ifdef DOTR_DREAMCAST
    Stream_002024D0 *s=request;
    Entry_00202220 *entry=(void *)s->track;
    if (ok && s->data && s->length<=(u32)s->size &&
        (entry->group==0 ? bind_pack(s,entry) : rh2_bind((u32 *)s->data,s->length))) {
        entry->state=(s32)s->data;
    } else {
        /* Transport failure is cleaned up by lSzFile_TermRequest. An
           invalid payload on a successful transfer belongs to us. */
        if (ok && s->owned && s->data) SzMem_Free((s32)s->data);
        if (entry->name) SzMem_Free((s32)entry->name);
        entry->name=NULL; entry->state=0;
    }
    *pending_for(entry)=0;
#else
    extern u16 D_002CE9FC[];
    Stream_002024D0 *stream = request;
    Track_002024D0 *track = stream->track;
    u8 *block;
    s32 kind;
    s32 remaining;
    s32 index;
    u8 *dest;
    s32 step;
    s32 value;
    s32 blockSize;
    s32 i;
    s32 offset;
    s32 chunk;
    s16 mode;
    u16 *names;

    if (ok != 0 && *stream->data != 0x324852) {
        if (stream->owned) {
            SzMem_Free((s32)stream->data);
        }
        ok = 0;
    }
    if (ok == 0) {
        if (track->buffer != 0) {
            SzMem_Free(track->buffer);
            track->buffer = 0;
        }
        track->data = NULL;
#ifdef DOTR_DREAMCAST
        *pending_for(track)=0;
#endif
        return;
    }
    track->data = stream->data;
#ifdef DOTR_DREAMCAST
    *pending_for(track)=0;
#endif
    if (track->count == 0) {
        mode = track->mode;
        index = 0;
        block = (u8 *)track->data;
        blockSize = ((s32 *)block)[2];
        kind = mode & 0xF;
        remaining = stream->size;
        if (kind == 0) {
            index = (mode >> 4) * 100;
        }
        i = 0;
        offset = index * blockSize;
        names = D_002CE9FC;
        chunk = blockSize >> 4;
        while (1) {
            value = i;
            dest = NULL;
            step = blockSize;
            if (*(s32 *)block == 0x324852) {
                dest = block;
                if (kind == 0 || kind == 2) {
                    value = index;
                    if (index != 0) {
                        {
                            s64 t = offset;
                            dest = (u8 *)(t + 0xB1B000);
                        }
                        RhMem_CopyMemory16(dest, block, chunk);
                    }
                    index++;
                    offset += blockSize;
                    if (kind == 0) {
                        step = 0x4800;
                    } else {
                        step = 0x1000;
                    }
                } else if (kind == 1) {
                    value = *names;
                } else {
                    step = ((s32 *)block)[2];
                }
                RhText_BindAddress((s32)dest);
            } else if (remaining < blockSize) {
                return;
            }
            switch (kind) {
            case 0:
                SzText_AddFile(1, value, 0, (s32)dest);
                break;
            case 1:
                SzText_AddFile(1, value, 0, (s32)dest);
                break;
            case 2:
                SzText_AddFile(2, value, 0, (s32)dest);
                break;
            case 3:
                SzText_AddFile(3, value, 0, (s32)dest);
                break;
            case 4:
                SzText_AddFile(4, value, 0, (s32)dest);
                break;
            case 5:
                SzText_AddFile(7, value, 0, (s32)dest);
                break;
            case 6:
                SzText_AddFile(8, value, 0, (s32)dest);
                break;
            case 7:
            case 8:
            case 9:
                SzText_AddFile(9, value, 0, (s32)dest);
                break;
            }
            block += step;
            remaining -= step;
            if (remaining <= 0) {
                return;
            }
            names++;
            i++;
        }
    } else {
        RhText_BindAddress((s32)track->data);
    }
#endif
}
#endif /* legacy merged texture loads */

typedef struct {
    s32 data;
    char *name;
    s8 flag0 : 1;
    s8 flag1 : 1;
    s8 flag2 : 1;
    s16 category : 13;
    s16 id;
} Slot_00202810;

/* A texture item by category and id. */
static inline void *find_00202810(s32 arg0, s32 arg1) {
    Slot_00202810 *entry = SzText_GetItem(arg0, arg1);
    if (entry != NULL && ITEM_READY(entry, entry->data)) {
        return entry;
    }
    return NULL;
}

/* A free texture item record, or NULL. */
static inline void *alloc_00202810(void) {
    DECLARE_ITEM_VIEW(Slot_00202810);
    Slot_00202810 *entry;
    s32 i;

    entry = textureItems_3;
    i = 0;
    do {
        if (entry->data == 0) {
            return entry;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return NULL;
}

/* Registers texture data already in memory at `data` as item `id` of category `category` (replacing any). */
s32 SzText_AddFile(s32 category, s32 id, char *name, s32 data) {
    Slot_00202810 *entry;

    if (category < 0 || category >= 10) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
#ifdef DOTR_DREAMCAST
    /* A pending read owns this key until its callback. A second slot with
     * the same key would become visible or be freed out of order. */
    if (!data || id>32767) return 0;
    entry=SzText_GetItem(category,id);
    if (entry && !ITEM_READY(entry, entry->data)) return 0;
#else
    entry = find_00202810(category, id);
#endif
    if (entry == NULL) {
        entry = alloc_00202810();
        if (entry == NULL) {
            return 0;
        }
    } else {
        SzText_Free(category, id);
    }
    entry->name = (name != NULL) ? SzMem_StrDup(name) : NULL;
    entry->data = data;
    entry->flag0 = 0;
    entry->flag1 = 0;
    entry->flag2 = 0;
    entry->category = category;
    entry->id = id;
    return 1;
}

typedef struct {
    s32 data;
    char *name;
    s8 flag0 : 1;
    s8 flag1 : 1;
    s8 flag2 : 1;
    s16 category : 13;
    s16 id;
} Slot_002029B0;

#ifdef DOTR_DREAMCAST
static void release_texture_slot(unsigned index) {
    Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    Slot_002029B0 *entry = &slots[index];
    if(entry->name) {
        SzMem_Free((s32)entry->name);
        entry->name = NULL;
    }

#ifndef DOTR_NATIVE_TEXTURES
    unsigned token = item_pack[index];
    if(token) {
        item_pack[index] = 0;
        /* A borrowed pack cannot extend the caller's lifetime. Revoke the
         * remaining child views before releasing its parent. */
        if(!entry->category && !pack_backing[token - 1].owned) {
            for(unsigned i = 0; i < 1024; ++i) {
                if(item_pack[i] == token) {
                    slots[i].data = 0;
                    item_pack[i] = 0;
                    --pack_backing[token - 1].refs;
                }
            }
        }
        if(!--pack_backing[token - 1].refs && pack_backing[token - 1].owned)
            SzMem_Free(pack_backing[token - 1].data);
    } else if(entry->flag2) {
        SzMem_Free(entry->data);
    }
#endif
    entry->data = 0;
}

#ifndef DOTR_NATIVE_TEXTURES
int dotr_text_retire_legacy_gallery(void) {
    const Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    for(unsigned i = 0; i < 1024; ++i) {
        if(item_pending[i] && slots[i].flag1)
            return -EAGAIN;
    }
    for(unsigned i = 0; i < 1024; ++i) {
        unsigned token = item_pack[i];
        if(token && pack_backing[token - 1].gallery)
            release_texture_slot(i);
    }
    return 0;
}
#endif

/* Deck portraits now come from DECKFACE. The old set 4 replaced only the
 * two player views, not the extra portraits used by the custom duel menu. */
int dotr_text_prepare_native_gallery(void) {
#ifndef DOTR_NATIVE_TEXTURES
    const Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    for(unsigned i = 0; i < 1024; ++i) {
        if(!item_pending[i]) continue;
        if((slots[i].category == 0 && (slots[i].id & 15) == 2) ||
           (slots[i].category == 2 && slots[i].id < 2))
            return -EAGAIN;
    }
    int status = dotr_text_retire_legacy_gallery();
    if(status < 0)
        return status;
    SzText_Free(2, 0);
    SzText_Free(2, 1);
#endif
    prepare_gallery_context(0);
    return 0;
}

#ifndef DOTR_NATIVE_TEXTURES
/* Practice replaces both players' portraits. The opening replaces only
 * player 0 and also supersedes the TEXETC range (set 16). Both retire
 * pictures and animation/event packs without deleting any live units. */
static bool scene_picture(const Slot_002029B0 *slot, bool opening) {
    switch(slot->category) {
    case 0: {
        const unsigned kind = slot->id & 15;
        /* A whole PICMINI parent may still supply non-player portraits.
         * Wait for its publication, but remove only the two player views. */
        return kind <= 1 || (kind == 2 && *pending_for(slot)) || kind == 5 || kind == 6 ||
               (opening && kind >= 7 && kind <= 9);
    }
    case 2:
        return slot->id == 0 || (!opening && slot->id == 1);
    default:
        return slot->category == 1 || slot->category == 7 || slot->category == 8 ||
               (opening && slot->category == 9);
    }
}

static int retire_scene_pictures(bool opening) {
    const Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    for(unsigned i = 0; i < 1024; ++i)
        if(item_pending[i] && scene_picture(&slots[i], opening))
            return -EAGAIN;
    for(unsigned i = 0; i < 1024; ++i)
        if(slots[i].data && scene_picture(&slots[i], opening))
            release_texture_slot(i);
    return 0;
}

int dotr_text_prepare_native_practice(void) {
    return retire_scene_pictures(false);
}

int dotr_text_retire_opening_pictures(void) {
    return retire_scene_pictures(true);
}

int dotr_text_prepare_native_starter(void) {
    const Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    for(unsigned i = 0; i < 1024; ++i) {
        if(!item_pending[i])
            continue;
        const Slot_002029B0 *entry = &slots[i];
        /* Category-zero pack kinds 0 and 1 both publish category-one
         * children, including the higher-numbered set-0 parents. */
        if(entry->category == 1 || (entry->category == 0 && (entry->id & 15) <= 1))
            return -EAGAIN;
    }
    clear_starter_textures();
    return 0;
}
#endif

int dotr_text_prepare_native_title(void) {
#ifndef DOTR_NATIVE_TEXTURES
    const Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    for(unsigned i = 0; i < SZTEXT_SLOT_COUNT; ++i) {
        if(!item_pending[i])
            continue;
        const Slot_002029B0 *entry = &slots[i];
        unsigned kind = entry->id & 15u;
        if(entry->category == 9 || (entry->category == 0 && kind >= 7 && kind <= 9))
            return -EAGAIN;
    }
    clear_title_textures();
#endif
    return 0;
}
#endif

/* Frees the texture items of `category` and `id` (-1 for any). Returns whether any was freed. */
s32 SzText_Free(s32 category, s32 id) {
    DECLARE_ITEM_VIEW(Slot_002029B0);
    Slot_002029B0 *entry;
    s32 i;
    s32 result;

    entry = textureItems_3;
    result = 0;
    i = 0;
    do {
        if (entry->data != 0 && (category < 0 || entry->category == category) &&
            (id < 0 || entry->id == id) && ITEM_READY(entry, entry->data)) {
#ifdef DOTR_DREAMCAST
            release_texture_slot(i);
#else
            if (entry->name != NULL) {
                SzMem_Free((s32)entry->name);
                entry->name = NULL;
            }
            if (entry->data != 0) {
                if (entry->flag2) {
                    SzMem_Free(entry->data);
                }
                entry->data = 0;
            }
#endif
            result = 1;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return result;
}

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_TEXT_REFERENCE)
/* Sends the requested texture items of `category` to GS memory. */
s32 SzText_DoRequest(s32 category, s32 address) {
    s32 sp3C;

    RhBase_SetVifPacketArea(SzText_DoRequest_Pipe(RhBase_GetVifPacketArea(), category, address, &sp3C));
    return sp3C;
}
#endif

typedef struct Record_00202B00 {
    s32 data;
    s32 unused;
    union {
        struct {
            s8 active : 1;
            s8 excluded : 1;
            s8 unused : 6;
        } flags;
        struct {
            s16 unused : 3;
            s16 category : 13;
        } category;
    } state;
    s16 padding;
} Record_00202B00;

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_TEXT_REFERENCE)
/* Sends the requested texture items of `category` (-1 for all) to GS memory from `address`; the space used through
   `outSize`. */
s32 SzText_DoRequest_Pipe(s32 packet, s32 category, s32 address, s32 *outSize) {
    DECLARE_ITEM_VIEW(Record_00202B00);
    Record_00202B00 *entry;
    s32 start;
    s32 i;
    s32 size;

    entry = textureItems_3;
    start = address;
    i = 0;
    do {
        if (entry->data != 0 && entry->state.flags.active && !entry->state.flags.excluded &&
            (category < 0 || entry->state.category.category == category)) {
            packet = SzText_Load_Pipe(packet, entry->data, address, (s32) &size);
            address += size;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    if (outSize != NULL) {
        *outSize = address - start;
    }
    return packet;
}
#endif

typedef struct Entry_00202BF0 {
    s32 value;
    s32 unk4;
    s8 enabled : 1;
    s8 pending : 1;
    s8 other : 6;
} Entry_00202BF0;

/* A texture item by category and id. */
static inline Entry_00202BF0 *lookup_00202BF0(s32 arg0, s32 arg1) {
    Entry_00202BF0 *entry;

    entry = SzText_GetItem(arg0, arg1);
    if ((entry != NULL) && ITEM_READY(entry, entry->value)) {
        return entry;
    }
    return NULL;
}

/* Asks for texture item `id` of category `category` to be sent to GS memory. Returns its data. */
s32 SzText_LoadRequest(s32 category, s32 id) {
    Entry_00202BF0 *entry;

    if ((category < 0) || (category >= 0xA)) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
    entry = lookup_00202BF0(category, id);
    if (entry == NULL) {
        return 0;
    }
    entry->enabled = 1;
    entry->pending = 0;
    return entry->value;
}

typedef struct Flags_00202CB0 {
    s8 active : 1;
    s8 enabled : 1;
    s8 unused : 6;
} Flags_00202CB0;

typedef struct Filter_00202CB0 {
    s16 unused : 3;
    s16 category : 13;
} Filter_00202CB0;

typedef struct Entry_00202CB0 {
    s32 handle;
    s32 unused;
    union {
        Flags_00202CB0 flags;
        Filter_00202CB0 filter;
    } state;
    s16 id;
} Entry_00202CB0;

/* Excludes (`enabled` 0) or includes a requested texture item. */
s32 SzText_SleepRequest(s32 category, s32 id, s32 enabled) {
    DECLARE_ITEM_VIEW(Entry_00202CB0);
    Entry_00202CB0 *entry;
    s32 i;
    s32 result;

    entry = textureItems_3;
    result = 0;
    i = 0;
    do {
        if (entry->handle != 0 && entry->state.flags.active != 0 &&
            (category < 0 || entry->state.filter.category == category) &&
            (id < 0 || entry->id == id)) {
            entry->state.flags.enabled = (s8)(enabled ? 1 : 0);
            result = 1;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return result;
}

typedef struct {
    s32 data;
    s32 unknown;
    s16 active : 1;
    s16 flags : 2;
    s16 category : 13;
    s16 id;
} Entry_00202D60;

#ifndef DOTR_DREAMCAST
extern Entry_00202D60 textureItems_3[]; /* original: gSzText_aItem */
#endif

/* Drops the request for texture item `id` of category `category`. */
s32 SzText_FreeRequest(s32 category, s32 id) {
    Entry_00202D60 *var_t0;
    s32 i;
    s32 var_v0;

#ifdef DOTR_DREAMCAST
    _Static_assert(sizeof(*var_t0)==12,"texture slot stride");
    var_t0=ITEM_VIEW(Entry_00202D60);
#else
    var_t0 = textureItems_3;
#endif
    var_v0 = 0;
    i = 0;
    do {
        if (var_t0->data != 0 && var_t0->active != 0) {
            if ((category < 0 || var_t0->category == category) &&
                (id < 0 || var_t0->id == id)) {
                var_v0 = 1;
                var_t0->active = 0;
            }
        }
        i += 1;
        var_t0++;
    } while (i < SZTEXT_SLOT_COUNT);
    return var_v0;
}

#ifdef DOTR_DREAMCAST
/* The native presenter owns its sampled textures. This updates only the
 * game's request bits, using the effect group lifetimes from Main_Draw. */
void dotr_text_finish_effect_requests(void) {
#ifdef DOTR_NATIVE_TEXTURES
    /* Only borrowed category 5 survives. Avoid walking the effect manager
     * at all on frames without an active texture request. */
    Entry_00202D60 *items=ITEM_VIEW(Entry_00202D60);
    for(unsigned i=0;i<SZTEXT_SLOT_COUNT;i++) {
        if(items[i].data && items[i].active) {
            if(!SzEffect_IsUse2(0,-1) && !SzEffect_IsUse2(1,-1))
                SzText_FreeRequest(5,-1);
            return;
        }
    }
#else
    unsigned groups=0;
    for(unsigned i=0;i<3;i++)
        if(SzEffect_IsUse2(i,-1)) groups |= 1u<<i;
    unsigned drop=0;
    if(!groups) drop |= 1u<<4;
    if(!(groups&3)) drop |= (1u<<5)|(1u<<8);
    if(!(groups&6)) drop |= 1u<<6;
    if(!drop) return;
    Entry_00202D60 *items=ITEM_VIEW(Entry_00202D60);
    for(unsigned i=0;i<SZTEXT_SLOT_COUNT;i++) {
        unsigned category=(unsigned)items[i].category;
        if(items[i].data && items[i].active && category<9 && (drop&(1u<<category)))
            items[i].active=0;
    }
#endif
}
#endif

#if !defined(DOTR_DREAMCAST) || defined(DOTR_TEST_TEXT_REFERENCE)
/* Starts handing out palette space at GS address `address`, `pages` pages of it. */
u16 SzText_InitClutManage(s16 address, s32 pages) {
    clutState = address;
    D_00322992 = (u16) ((s32) ((s32) (pages << 0xD) >> 6) >> 2);
    D_00322994 = 0;
    return D_00322992;
}

typedef struct Fields_00202E30 {
    u8 padding[0x40];
    u16 field40;
    u16 field42;
} Fields_00202E30;

/* The palette size of a TIM2 picture. */
s32 SzText_GetClutSize(void *header) {
    s32 multiplier;
    s32 shift;
    s32 result;

    switch (((Fields_00202E30 *)header)->field40) {
    case 0x14:
        shift = 4;
        break;
    case 0x13:
        shift = 8;
        break;
    default:
        return 0;
    }

    switch (((Fields_00202E30 *)header)->field42) {
    case 0:
        multiplier = 4;
        break;
    case 2:
    case 0xA:
        multiplier = 2;
        break;
    default:
        return 0;
    }

    result = ((1 << shift) * multiplier / 64) / 4;
    return result <= 0 ? 1 : result;
}

typedef struct {
    u16 base;
    u16 capacity;
    u16 used;
} Buffer_00202F00;

/* Takes `count` units of palette space; returns their GS address, or -1 if there is no room. */
s32 SzText_GetClutGsAddr(s32 count) {
    s32 temp_v0;
    Buffer_00202F00 *buffer = (Buffer_00202F00 *)&clutState;

    if (((u16) D_00322994 + count) > (s32) D_00322992) {
        return -1;
    }
    temp_v0 = buffer->base + buffer->used;
    buffer->used += count;
    return temp_v0;
}

/* Sends a TIM2 picture to GS memory. */
void SzText_Load(s32 data, s32 address, s32 outSize) {
    RhBase_SetVifPacketArea(SzText_Load_Pipe(RhBase_GetVifPacketArea(), data, address, outSize));
}

typedef struct Tex0_00202FB0 {
    u64 base : 14;
    u64 reserved0 : 23;
    u64 clut : 14;
    u64 reserved1 : 13;
} Tex0_00202FB0;

typedef struct Header_00202FB0 {
    s32 dataOffset;
    s32 dataSize;
    u8 reserved0[0x18];
    Tex0_00202FB0 tex0;
    u8 reserved1[0x20];
    s32 packetCount;
} Header_00202FB0;

typedef struct Packet_00202FB0 {
    u8 reserved0[0x24];
    u16 base : 14;
    u16 reserved1 : 2;
    u8 reserved2[0xA];
} Packet_00202FB0;

typedef struct Range_00202FB0 {
    u16 base;
    u16 size;
    u16 used;
} Range_00202FB0;

/* Palette space of `size`, or -1. */
/* clutState starts a {base, size, used} record of three shorts. */
static inline s32 allocate_00202FB0(s32 size) {
    Range_00202FB0 *range = (Range_00202FB0 *)&clutState;
    s32 base;

    if ((u16)(&clutState)[2] + size > (u16)(&clutState)[1]) {
        return -1;
    }
    base = range->base + range->used;
    range->used += size;
    return base;
}

/* Restarts the palette space. */
static inline u16 reset_00202FB0(s16 base) {
    clutState = base;
    (&clutState)[1] = 0x20;
    (&clutState)[2] = 0;
    return (u16)(&clutState)[1];
}

/* Sends the TIM2 picture at `data` to GS memory at `address` (its palette where there is space); the space used
   through `outSize`. */
s32 SzText_Load_Pipe(s32 out, s32 data, s32 address, s32 outSize) {
#ifndef DOTR_DREAMCAST
    extern s32 RhMem_CopyMemory16();
#endif
    Header_00202FB0 *header = (Header_00202FB0 *)(data + 0x10);
    Packet_00202FB0 *packet = (Packet_00202FB0 *)out;
    s32 clutSize;
    s32 clutBase;
    s32 start = address;
    s32 count;

    clutBase = 0;
    if (outSize != 0) {
        *(s32 *)outSize = 0;
    }
    if (data == 0) {
        return out;
    }

    if ((clutSize = SzText_GetClutSize(header)) > 0) {
        clutBase = allocate_00202FB0(clutSize);
        if (clutBase < 0) {
            address += reset_00202FB0(address);
            clutBase = allocate_00202FB0(clutSize);
        }
    }

    out = (s32)RhMem_CopyMemory16((void *)out, (void *)(data + header->dataOffset), header->dataSize >> 4);
    header->tex0.base = address;
    header->tex0.clut = clutBase;
    count = header->packetCount;
    if (clutSize != 0) {
        count--;
        packet->base = clutBase;
        packet++;
    }
    while (count--) {
        packet->base = address;
        address += 0x20;
        packet++;
    }
    if (outSize != 0) {
        *(s32 *)outSize = address - start;
    }
    return out;
}
#endif
