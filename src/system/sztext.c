/* Text and texture files (SzText_*). */

#include "common.h"

/* Native scenes own all disc textures. Only the eight borrowed category-5
 * battle/summon entries (IDs 0..7) still use this request interface. */
#define SZTEXT_SLOT_COUNT 8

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

/* All three retail labels refer to one array of 12-byte records.
 * Keep the port's asynchronous state outside those records: cached and
 * uncached Dreamcast pointers both legitimately have bit 31 set. */
static _Alignas(16) u8 item_storage[SZTEXT_SLOT_COUNT * 12];
static s16 palette_state[3];
#define clutState palette_state[0]
#define D_00322992 ((u16 *)palette_state)[1]
#define D_00322994 palette_state[2]
#define ITEM_VIEW(T) ((T *)(void *)item_storage)
#define DECLARE_ITEM_VIEW(T) _Static_assert(sizeof(T)==12,"texture slot stride"); T *const textureItems_3=ITEM_VIEW(T)
#define ITEM_READY(entry, word) 1 /* registered by value, no file callbacks */

typedef struct Record_002007D0 {
    s32 value0;
    s32 value4;
    s8 flag0 : 1;
    s8 flag1 : 1;
    s8 flag2 : 1;
    s16 index : 13;
    s16 valueA;
} Record_002007D0;

/* Clears the texture item table. */
void SzText_Init(void) {
    Record_002007D0 *record;
    s32 i;

    _Static_assert(sizeof(*record)==12,"texture slot stride");
    SzText_Free(-1,-1);
    record=ITEM_VIEW(Record_002007D0);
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

_Static_assert(sizeof(Entry_002008A0)==12,"texture slot stride");
#define textureItems ITEM_VIEW(Entry_002008A0)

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

_Static_assert(sizeof(Slot_002009E0)==12,"texture slot stride");
#define textureItems_2 ITEM_VIEW(Slot_002009E0)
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
    /* A pending read owns this key until its callback. A second slot with
     * the same key would become visible or be freed out of order. */
    if (!data || id>32767) return 0;
    entry=SzText_GetItem(category,id);
    if (entry && !ITEM_READY(entry, entry->data)) return 0;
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

static void release_texture_slot(unsigned index) {
    Slot_002029B0 *slots = ITEM_VIEW(Slot_002029B0);
    Slot_002029B0 *entry = &slots[index];
    if(entry->name) {
        SzMem_Free((s32)entry->name);
        entry->name = NULL;
    }

    entry->data = 0;
}

/* Deck portraits now come from DECKFACE. The old set 4 replaced only the
 * two player views, not the extra portraits used by the custom duel menu. */
int dotr_text_prepare_native_gallery(void) {
    prepare_gallery_context(0);
    return 0;
}

int dotr_text_prepare_native_title(void) {
    return 0;
}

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
            release_texture_slot(i);
            result = 1;
        }
        i++;
        entry++;
    } while (i < SZTEXT_SLOT_COUNT);
    return result;
}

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

/* Mark a borrowed effect texture active and return its registered address. */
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

/* Drops the request for texture item `id` of category `category`. */
s32 SzText_FreeRequest(s32 category, s32 id) {
    Entry_00202D60 *var_t0;
    s32 i;
    s32 var_v0;

    _Static_assert(sizeof(*var_t0)==12,"texture slot stride");
    var_t0=ITEM_VIEW(Entry_00202D60);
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

/* The native presenter owns its sampled textures. This updates only the
 * game's request bits, using the effect group lifetimes from Main_Draw. */
void dotr_text_finish_effect_requests(void) {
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
}
