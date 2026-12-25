#include "duel_window_media.h"
#ifdef DOTR_SCENE_BANKS
#include "dreamcast/deck_entry.h"
#include "dreamcast/loading.h"
#endif
#include "practice_palette.h"
#include "ready_texture_read.h"
#include "duel_banner_font_asset.h"
#include "duel_panel_ranges.h"
#include "duel_fx_ranges.h"
#include "duel_curse_ranges.h"
#include "duel_numeral_ranges.h"
#include "duel_spark_ranges.h"
#include "duel_direct_effect_ranges.h"
#include "duel_bolt_range.h"
#include "duel_hit_range.h"

_Static_assert(DOTR_DUEL_SPARK_COLORS == (unsigned)DOTR_DUEL_SPARK_PALETTE_COUNT, "spark palette span");
#include "duel_later_portraits.h"
#include "duel_guide_assets.inc"
#include "duel_guide_extent.inc"
#include "duel_base_ranges.inc"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static const char duel_base_path[] = "UI/DUELBASE.PVR";
static const int16_t practice_portrait_rows[2] = {60, 0};
#ifdef DOTR_DUEL_PORTRAIT_ROWS
enum { FACE_BYTES = 4096, FACE_COUNT = 699, FACE_FILE_BYTES = 700 * FACE_BYTES };
static const uint8_t portrait_hashes[][32] = {
#include "duel_portrait_rows.inc"
};
_Static_assert(sizeof(portrait_hashes) == FACE_COUNT * 32, "incomplete portrait index");
#endif
enum { DUEL_PALETTE_STAGING_BYTES = DOTR_MODEL_SECTOR_BYTES };
_Static_assert(sizeof(((dotr_duel_window_media_t *)0)->digit_palette) ==
               DOTR_DUEL_PANEL_PALETTE_BYTES, "digit palette size");
_Static_assert(sizeof(((dotr_duel_window_media_t *)0)->effect_palette) ==
               DOTR_DUEL_FX_PALETTE_BYTES, "effect palette size");
_Static_assert(sizeof(((dotr_duel_window_media_t *)0)->curse_palette) ==
               DOTR_DUEL_CURSE_PALETTE_COUNT * sizeof(uint32_t), "curse palette size");
_Static_assert(DOTR_DUEL_FX_PALETTE_FIRST + DOTR_DUEL_FX_PALETTE_COUNT ==
               (unsigned)DOTR_DUEL_CURSE_PALETTE_FIRST, "adjacent palette ranges");

static bool overlaps_effect_palette(unsigned pal4_bank, unsigned end_index) {
    const unsigned start = 16 * pal4_bank;
    const unsigned first = 256 * DOTR_DUEL_FX_PALETTE_BANK + DOTR_DUEL_FX_PALETTE_FIRST;
    return start < 256 * DOTR_DUEL_FX_PALETTE_BANK + end_index && start + 16 > first;
}

int dotr_duel_window_media_begin(dotr_duel_window_media_t *owner, uint32_t medium, unsigned first_bank) {
    if(!owner || !medium || first_bank > 2)
        return -EINVAL;
    if(owner->generation || owner->closing)
        return -EBUSY;
    void *staging = aligned_alloc(32, DUEL_PALETTE_STAGING_BYTES);
    if(!staging)
        return -ENOMEM;
    const int status = dotr_duel_windows_begin(&owner->assets, medium, first_bank, &owner->generation);
    if(status < 0) {
        free(staging);
        return status;
    }
    owner->staging = staging;
    owner->medium = medium;
    owner->chunk = 0;
    return 0;
}

int dotr_duel_window_media_begin_practice(dotr_duel_window_media_t *owner, uint32_t medium,
                                         unsigned first_bank, unsigned digit_bank, unsigned button_bank,
                                         const int16_t portrait_rows[2],
                                         const dotr_practice_palette_t *profile) {
    if(!portrait_rows || !profile || !profile->hud || first_bank != 0 ||
       digit_bank == DOTR_DUEL_LESSON_BANK || button_bank == DOTR_DUEL_LESSON_BANK ||
       digit_bank > 63 || button_bank > 63 ||
       digit_bank == button_bank || button_bank / 16 == first_bank ||
       button_bank / 16 == first_bank + 1 ||
       digit_bank / 16 == first_bank || digit_bank / 16 == first_bank + 1)
        return -EINVAL;
    const dotr_model_extent_t *later = NULL;
    unsigned part = 0;
    if(memcmp(portrait_rows, practice_portrait_rows, sizeof(practice_portrait_rows))) {
        for(unsigned i = 0; i < sizeof(dotr_duel_later_portraits) / sizeof(*dotr_duel_later_portraits); ++i) {
            if(!memcmp(portrait_rows, dotr_duel_later_portraits[i].rows, sizeof(practice_portrait_rows))) {
                later = &dotr_duel_later_portraits[i].extent;
                break;
            }
        }
        if(!later) {
#ifdef DOTR_DUEL_PORTRAIT_ROWS
            if((unsigned)portrait_rows[0] >= FACE_COUNT || (unsigned)portrait_rows[1] >= FACE_COUNT)
                return -ENOENT;
            part = 1;
#else
            return -ENOENT;
#endif
        }
    }
    int status = dotr_duel_window_media_begin(owner, medium, first_bank);
    if(!status) {
        owner->with_panels = true;
        owner->assets.practice = profile;
        owner->digit_bank = digit_bank;
        owner->button_bank = button_bank;
        memcpy(owner->portrait_rows, portrait_rows, sizeof(owner->portrait_rows));
        owner->later_portraits = later;
        owner->portrait_part = part;
    }
    return status;
}

int dotr_duel_window_media_enable_bases(dotr_duel_window_media_t *owner,
                                       unsigned bank, pvr_filter_mode_t filter,
                                       pvr_uv_clamp_t clamp) {
    if(!owner || !owner->with_panels || bank >= 4 ||
       bank == owner->assets.bank || bank == owner->assets.bank + 1 ||
       bank == owner->digit_bank / 16 || bank == owner->button_bank / 16 ||
       (filter != PVR_FILTER_NONE && filter != PVR_FILTER_BILINEAR) ||
       (unsigned)clamp > PVR_UVCLAMP_UV)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_bases)
        return -EBUSY;
    if((owner->assets.practice && bank == DOTR_DUEL_LESSON_BANK / 16) ||
       (owner->with_effects && bank == DOTR_DUEL_FX_PALETTE_BANK))
        return -EINVAL;
    owner->with_bases = true;
    owner->base_bank = bank;
    owner->base_filter = filter;
    owner->base_clamp = clamp;
    return 0;
}

/* Deck owns the two ordinary PAL8 banks and PAL4 slots 32/33. The first
 * seventy cells match DUELFONT; the remaining cells include Custom Duel. */
static const dotr_model_extent_t deck_font_extent={
    .logical_bytes=32768,.stored_bytes=32768,
    .sha256={0x81,0xf5,0xfe,0x77,0xde,0x56,0xb4,0x50,0x3d,0x5b,0xa8,0x9f,0x7e,0x86,0xe9,0xc6,
             0xc8,0x0e,0x67,0x04,0x78,0x60,0x42,0x61,0x8f,0x0a,0xe4,0x49,0x9d,0xc9,0x31,0x0e}
};

int dotr_duel_window_media_begin_map(dotr_duel_window_media_t *owner,uint32_t medium) {
    int rc=dotr_duel_window_media_begin(owner,medium,0);
    if(rc) return rc;
    owner->with_panels=true;
    owner->digit_bank=32;
    owner->button_bank=33;
    memcpy(owner->portrait_rows,practice_portrait_rows,sizeof(owner->portrait_rows));
    return 0;
}

int dotr_duel_window_media_begin_deck(dotr_duel_window_media_t *owner,uint32_t medium) {
    int rc=dotr_duel_window_media_begin_map(owner,medium);
    if(rc) return rc;
    owner->with_banner_font=true;
    owner->deck_font=true;
    return 0;
}

int dotr_duel_window_media_enable_banner_font(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_panels)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_banner_font)
        return -EBUSY;
    owner->with_banner_font = true;
    return 0;
}

static int enable_effects(dotr_duel_window_media_t *owner, bool with_atlas) {
    const unsigned end = DOTR_DUEL_FX_PALETTE_FIRST + DOTR_DUEL_FX_PALETTE_COUNT;
    if(!owner || !owner->with_panels || owner->assets.bank + 1 >= DOTR_DUEL_FX_PALETTE_BANK ||
       (owner->with_bases && owner->base_bank == DOTR_DUEL_FX_PALETTE_BANK) ||
       overlaps_effect_palette(owner->digit_bank, end) || overlaps_effect_palette(owner->button_bank, end))
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_effects)
        return -EBUSY;
    owner->with_effects = true;
    owner->with_clash_atlas = with_atlas;
    return 0;
}

int dotr_duel_window_media_enable_effects(dotr_duel_window_media_t *owner) {
    return enable_effects(owner, true);
}

int dotr_duel_window_media_enable_compact_effects(dotr_duel_window_media_t *owner) {
    return enable_effects(owner, false);
}

int dotr_duel_window_media_enable_curse(dotr_duel_window_media_t *owner) {
    const unsigned end = DOTR_DUEL_CURSE_PALETTE_FIRST + DOTR_DUEL_CURSE_PALETTE_COUNT;
    if(!owner || !owner->with_effects || overlaps_effect_palette(owner->digit_bank, end) ||
       overlaps_effect_palette(owner->button_bank, end))
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_curse)
        return -EBUSY;
    owner->with_curse = true;
    return 0;
}

int dotr_duel_window_media_enable_numerals(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_effects || owner->digit_bank == DOTR_DUEL_NUMERAL_PALETTE_BANK ||
       owner->button_bank == DOTR_DUEL_NUMERAL_PALETTE_BANK)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_numerals)
        return -EBUSY;
    owner->with_numerals = true;
    return 0;
}

static bool overlaps_spark_palette(unsigned bank) {
    const unsigned begin = bank * 16;
    const unsigned lo = DOTR_DUEL_FX_PALETTE_BANK * 256 + DOTR_DUEL_SPARK_PALETTE_FIRST;
    return begin < lo + DOTR_DUEL_SPARK_PALETTE_COUNT && begin + 16 > lo;
}

int dotr_duel_window_media_enable_sparks(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_effects || overlaps_spark_palette(owner->digit_bank) ||
       overlaps_spark_palette(owner->button_bank))
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_sparks)
        return -EBUSY;
    owner->with_sparks = true;
    return 0;
}

int dotr_duel_window_media_enable_glow(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_sparks)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_glow)
        return -EBUSY;
    owner->with_glow = true;
    return 0;
}

int dotr_duel_window_media_enable_activation(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_glow || !owner->with_curse)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_activation)
        return -EBUSY;
    owner->with_activation = true;
    return 0;
}

enum { DUEL_BASE_FIRST_CHUNK = DOTR_DUEL_HUD_CHUNKS + DOTR_DUEL_PANEL_RANGE_COUNT + 1 };

int dotr_duel_window_media_enable_bolts(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_curse || !owner->with_glow)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_bolts)
        return -EBUSY;
    owner->with_bolts = true;
    return 0;
}

int dotr_duel_window_media_enable_hit(dotr_duel_window_media_t *owner) {
    if(!owner || !owner->with_effects)
        return -EINVAL;
    if(owner->closing || owner->transfer || owner->chunk || owner->with_hit)
        return -EBUSY;
    owner->with_hit = true;
    return 0;
}

static unsigned banner_font_chunk(const dotr_duel_window_media_t *owner) {
    return DUEL_BASE_FIRST_CHUNK + (owner->with_bases ? DUEL_BASE_RANGE_COUNT : 0);
}

/* Both banner users need the Maple pad. Only Practice samples lesson text. */
static unsigned effects_first_chunk(const dotr_duel_window_media_t *owner) {
    return banner_font_chunk(owner) + (owner->with_banner_font ? (owner->deck_font ? 2 : 3) : 0);
}

static unsigned effect_member(const dotr_duel_window_media_t *owner) {
    const unsigned ordinal = owner->chunk - effects_first_chunk(owner);
    if(owner->with_clash_atlas)
        return ordinal;
    return ordinal ? DOTR_DUEL_FX_DEFEAT : DOTR_DUEL_FX_PALETTE;
}

static unsigned curse_first_chunk(const dotr_duel_window_media_t *owner) {
    return effects_first_chunk(owner) + (owner->with_clash_atlas ? DOTR_DUEL_FX_RANGE_COUNT : 2);
}

static unsigned numeral_first_chunk(const dotr_duel_window_media_t *owner) {
    return curse_first_chunk(owner) + (owner->with_curse ? DOTR_DUEL_CURSE_RANGE_COUNT : 0);
}

static unsigned spark_chunk(const dotr_duel_window_media_t *owner) {
    return numeral_first_chunk(owner) + (owner->with_numerals ? DOTR_DUEL_NUMERAL_RANGE_COUNT : 0);
}

static unsigned glow_chunk(const dotr_duel_window_media_t *owner) {
    return spark_chunk(owner) + owner->with_sparks;
}

static unsigned bolt_chunk(const dotr_duel_window_media_t *owner) {
    return glow_chunk(owner) + owner->with_glow;
}

static unsigned hit_chunk(const dotr_duel_window_media_t *owner) {
    return bolt_chunk(owner) + owner->with_bolts;
}

static unsigned media_chunks(const dotr_duel_window_media_t *owner) {
    if(!owner->with_panels)
        return DOTR_DUEL_HUD_CHUNKS;
    if(!owner->with_effects)
        return effects_first_chunk(owner);
    return hit_chunk(owner) + owner->with_hit;
}

#ifdef DOTR_SCENE_BANKS
/* Only SzGame_SetMode can bridge these disjoint renderer lifetimes. Never
 * retain the bank into a loading loop if no compatible owner took it. */
static dotr_duel_window_media_t *handoff;
static uint32_t switch_epoch;
static bool switching;

static bool menu_mode(int mode) {
    return mode==6 || mode==8 || mode==9 || mode==11 || mode==13 || mode==15;
}

void dotr_menu_windows_begin_switch(int from, int to) {
    switching=menu_mode(from) && menu_mode(to) && dotr_loading_media_epoch(&switch_epoch);
}

void dotr_menu_windows_offer(dotr_duel_window_media_t *owner, uint32_t medium) {
    if(!switching || !owner->deck_font || owner->closing || owner->failure ||
       owner->chunk!=media_chunks(owner) || dotr_duel_windows_ready(&owner->assets,medium))
        return;
    for(unsigned i=0;i<DOTR_DUEL_WINDOWS_FRAMES;++i)
        if(owner->assets.frames[i]) return;

    /* The final chunk already retired the writer and freed staging. Move
     * the idle owner, not texture bytes. Failure just takes the cold path. */
    handoff=aligned_alloc(32,(sizeof *handoff+31u)&~31u);
    if(!handoff) return;
    *handoff=*owner;
    memset(owner,0,sizeof *owner);
    switching=false;
}

void dotr_menu_windows_take(dotr_duel_window_media_t *owner, uint32_t medium) {
    uint32_t epoch;
    if(!handoff || !dotr_loading_media_epoch(&epoch) || epoch!=switch_epoch) return;
    *owner=*handoff;
    free(handoff);
    handoff=NULL;
    /* Rebind the destination listener and rebuild headers against this
     * owner's surfaces. Palette RAM may have changed during the switch. */
    owner->medium=owner->assets.medium=medium;
    owner->assets.active=owner->panel_palettes_active=owner->panel_materials_ready=false;
}

void dotr_menu_windows_end_switch(void) {
    switching=false;
    if(handoff) {
        /* No request or replay ticket can accompany an offered owner. */
        dotr_duel_window_media_close(handoff);
        free(handoff);
        handoff=NULL;
    }
}
#endif

static int release_chunk(dotr_duel_window_media_t *owner) {
    const int status = dotr_model_release(&owner->reader, owner->transfer);
    if(!status) {
        owner->transfer = 0;
        owner->reader_leased = false;
    }
    return status;
}

static int start_chunk(dotr_duel_window_media_t *owner, dotr_model_verify_t verify) {
    const unsigned n = owner->chunk;
    const dotr_practice_palette_t *profile = owner->assets.practice;
    if(n == 0 && profile)
        return dotr_model_begin(&owner->reader, DOTR_PRACTICE_PALETTE_PATH, profile->pack_bytes,
                                &profile->colors, owner->staging, DUEL_PALETTE_STAGING_BYTES,
                                verify, &owner->transfer);
    if(n == 0)
        return dotr_duel_hud_begin(&owner->reader, n, owner->staging,
                                   DUEL_PALETTE_STAGING_BYTES, verify, &owner->transfer);

    const char *path;
    size_t file_bytes;
    const dotr_model_extent_t *extent;
    if(owner->with_sparks && n == spark_chunk(owner)) {
        path = dotr_duel_spark_path;
        file_bytes = DUEL_DIRECT_SPARK_BYTES;
        extent = &duel_direct_spark_palette;
    } else if(owner->with_numerals && n == numeral_first_chunk(owner)) {
        path = dotr_duel_numeral_path;
        file_bytes = DOTR_DUEL_NUMERAL_FILE_BYTES;
        extent = &dotr_duel_numeral_ranges[DOTR_DUEL_NUMERAL_PALETTE];
    } else if(owner->with_curse && n == curse_first_chunk(owner)) {
        path = dotr_duel_curse_path;
        file_bytes = DOTR_DUEL_CURSE_FILE_BYTES;
        extent = &dotr_duel_curse_ranges[DOTR_DUEL_CURSE_PALETTE];
    } else if(owner->with_effects && n == effects_first_chunk(owner)) {
        path = dotr_duel_fx_path;
        file_bytes = DOTR_DUEL_FX_FILE_BYTES;
        extent = &dotr_duel_fx_ranges[DOTR_DUEL_FX_PALETTE];
    } else if(n == DUEL_BASE_FIRST_CHUNK + DUEL_BASE_PALETTE) {
        path = duel_base_path;
        file_bytes = DUEL_BASE_BYTES;
        extent = &duel_base_ranges[DUEL_BASE_PALETTE];
    } else if(n == DOTR_DUEL_HUD_CHUNKS + DOTR_DUEL_PANEL_PALETTE) {
        path = dotr_duel_panel_path;
        file_bytes = DOTR_DUEL_PANEL_FILE_BYTES;
        extent = &dotr_duel_panel_ranges[DOTR_DUEL_PANEL_PALETTE];
    } else {
        return -EINVAL;
    }
    return dotr_model_begin(&owner->reader, path, file_bytes, extent, owner->staging,
                            DUEL_PALETTE_STAGING_BYTES, verify, &owner->transfer);
}

static int consume_chunk(dotr_duel_window_media_t *owner, const void *data, size_t bytes) {
    void *palette;
    size_t palette_bytes;
    const unsigned n = owner->chunk;
    if(owner->with_sparks && n == spark_chunk(owner)) {
        palette = owner->spark_palette;
        palette_bytes = sizeof(owner->spark_palette);
    } else if(owner->with_numerals && n == numeral_first_chunk(owner)) {
        palette = owner->numeral_palette;
        palette_bytes = sizeof(owner->numeral_palette);
    } else if(owner->with_curse && n == curse_first_chunk(owner)) {
        palette = owner->curse_palette;
        palette_bytes = sizeof(owner->curse_palette);
    } else if(owner->with_effects && n == effects_first_chunk(owner)) {
        palette = owner->effect_palette;
        palette_bytes = sizeof(owner->effect_palette);
    } else if(n == DUEL_BASE_FIRST_CHUNK + DUEL_BASE_PALETTE) {
        palette = owner->base_palette;
        palette_bytes = sizeof(owner->base_palette);
    } else if(n == DOTR_DUEL_HUD_CHUNKS + DOTR_DUEL_PANEL_PALETTE) {
        palette = owner->digit_palette;
        palette_bytes = DOTR_DUEL_PANEL_PALETTE_BYTES;
    } else if(n == 0) {
        return dotr_duel_windows_palette(&owner->assets, owner->generation, owner->medium,
                                         data, bytes);
    } else {
        return -EINVAL;
    }
    if(bytes < palette_bytes)
        return -EBADMSG;
    memcpy(palette, data, palette_bytes);
    return 0;
}

typedef struct {
    const char *path;
    const dotr_model_extent_t *extent;
    pvr_txr_surface_t *surface;
    size_t file_bytes, offset;
    unsigned width, height;
    pvr_txr_surface_format_t format;
    const dotr_duel_hud_chunk_t *hud;
} direct_chunk_t;

static const dotr_model_extent_t controller_extent = {
    .logical_bytes = 2048, .stored_bytes = 2048,
    .sha256 = {0x9c,0x75,0xfa,0x92,0x52,0xaf,0xc4,0x95,0x4b,0xd9,0xf4,0xa2,0x1c,0xd7,0x06,0x2b,
               0x9d,0x54,0x2c,0xa6,0x8a,0x45,0xdf,0xee,0x69,0xc0,0x12,0x3a,0x78,0xf0,0x30,0x81}
};
static const dotr_model_extent_t lesson_extent = {
    .logical_bytes = 32768, .stored_bytes = 32768,
    .sha256 = {0x9c,0x55,0x69,0xc7,0xec,0x9f,0x40,0xc2,0xbd,0x30,0x86,0x6e,0x84,0x33,0x54,0xd6,
               0x62,0x7f,0x85,0x59,0xc7,0xdc,0xd0,0x98,0xe4,0x0c,0xf3,0x1b,0xf7,0xf6,0xdd,0x0c}
};

static direct_chunk_t direct_chunk(dotr_duel_window_media_t *owner) {
    const unsigned n=owner->chunk;
    if(n<DOTR_DUEL_HUD_CHUNKS) {
        const dotr_practice_palette_t *profile = owner->assets.practice;
        if(profile && n) {
            const dotr_duel_hud_chunk_t *part = &profile->hud[n-1];
            return (direct_chunk_t){.path="/cd/" DOTR_PRACTICE_PALETTE_PATH, .extent=&part->extent,
                .file_bytes=profile->pack_bytes, .offset=part->destination_offset, .hud=part};
        }
        const dotr_duel_hud_chunk_t *hud=dotr_duel_hud_chunk(n);
        return hud->member ? (direct_chunk_t){.path="/cd/UI/DUELHUD.PVR",.extent=&hud->extent,
            .file_bytes=2048+2*256*256,.offset=hud->destination_offset,.hud=hud} : (direct_chunk_t){0};
    }
    if(owner->with_hit && n==hit_chunk(owner))
        return (direct_chunk_t){"/cd/UI/DUELHIT.PVR",&dotr_duel_hit_extent,&owner->hit,
            DOTR_DUEL_HIT_BYTES,0,DOTR_DUEL_HIT_SIZE,DOTR_DUEL_HIT_SIZE,PVR_TXR_SURFACE_PAL8BPP,NULL};
    if(owner->with_bolts && n==bolt_chunk(owner))
        return (direct_chunk_t){"/cd/UI/DUELBOLT.PVR",&dotr_duel_bolt_extent,&owner->bolts,
            DOTR_DUEL_BOLT_BYTES,0,DOTR_DUEL_BOLT_SIZE,DOTR_DUEL_BOLT_SIZE,PVR_TXR_SURFACE_PAL8BPP,NULL};
    if(owner->with_glow && n==glow_chunk(owner)) {
        unsigned index = owner->glow_member;
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
        if(index==DOTR_DUEL_GLOW_SEAL_BOARDS || index==DOTR_DUEL_GLOW_SEAL_CELLS)
            return (direct_chunk_t){"/cd/UI/SEALS.PVR",&duel_direct_seals[index-DOTR_DUEL_GLOW_SEAL_BOARDS],
                &owner->glow[index],49152,0,128,index==DOTR_DUEL_GLOW_SEAL_BOARDS?128u:64u,
                PVR_TXR_SURFACE_ARGB1555,NULL};
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
        if(index==DOTR_DUEL_GLOW_HOMING)
            return (direct_chunk_t){"/cd/UI/HOMING.PVR",&duel_direct_homing,&owner->glow[index],
                32768,0,128,128,PVR_TXR_SURFACE_ARGB1555,NULL};
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_C523
        if(index == DOTR_DUEL_GLOW_MOTES)
            return (direct_chunk_t){"/cd/UI/DUELMOTE.PVR", &duel_direct_motes, &owner->glow[index],
                32768, 0, 128, 128, PVR_TXR_SURFACE_ARGB1555, NULL};
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_BOARDS
        if(index == DOTR_DUEL_GLOW_BOARD0 || index == DOTR_DUEL_GLOW_BOARD1)
            return (direct_chunk_t){"/cd/UI/DUELFAN.PVR", &duel_direct_board[index-DOTR_DUEL_GLOW_BOARD0],
                &owner->glow[index], 4096, 0, 32, 32, PVR_TXR_SURFACE_ARGB1555, NULL};
#endif
        pvr_txr_surface_t *surface = index < DOTR_DUEL_GLOW_COUNT ?
            &owner->glow[index] : &owner->activation_ring;
        if(index == DOTR_DUEL_GLOW_COUNT)
            index = DOTR_DUEL_GLOW_CREST + 1; /* optional activation cell in the original file */
        return (direct_chunk_t){"/cd/UI/DUELGLOW.PVR", &duel_direct_glow[index].extent, surface,
            DUEL_DIRECT_GLOW_BYTES, 0, duel_direct_glow[index].width, duel_direct_glow[index].height,
            PVR_TXR_SURFACE_PAL8BPP, NULL};
    }
    if(owner->with_sparks && n==spark_chunk(owner))
        return owner->spark_palette_ready ?
            (direct_chunk_t){"/cd/UI/DUELSPRK.PVR", &duel_direct_spark_texels, &owner->sparks,
                DUEL_DIRECT_SPARK_BYTES, 0, DOTR_DUEL_SPARK_SIZE, DOTR_DUEL_SPARK_SIZE,
                PVR_TXR_SURFACE_PAL8BPP, NULL} : (direct_chunk_t){0};
    if(owner->with_numerals && n>=numeral_first_chunk(owner)) {
        const unsigned member=n-numeral_first_chunk(owner);
        if(member==DOTR_DUEL_NUMERAL_PALETTE) return (direct_chunk_t){0};
        return (direct_chunk_t){"/cd/UI/DUELNUM.PVR",&dotr_duel_numeral_ranges[member],&owner->numerals,
            DOTR_DUEL_NUMERAL_FILE_BYTES,0,DOTR_DUEL_NUMERAL_WIDTH,DOTR_DUEL_NUMERAL_HEIGHT,
            PVR_TXR_SURFACE_PAL4BPP,NULL};
    }
    if(owner->with_curse && n>=curse_first_chunk(owner)) {
        const unsigned member=n-curse_first_chunk(owner);
        if(member==DOTR_DUEL_CURSE_PALETTE) return (direct_chunk_t){0};
        return (direct_chunk_t){"/cd/UI/DUELCRS.PVR",&dotr_duel_curse_ranges[member],
            &owner->curse[member-DOTR_DUEL_CURSE_FRAME_0],DOTR_DUEL_CURSE_FILE_BYTES,0,32,64,
            PVR_TXR_SURFACE_PAL8BPP,NULL};
    }
    if(owner->with_effects && n>=effects_first_chunk(owner)) {
        const unsigned member=effect_member(owner);
        if(member==DOTR_DUEL_FX_PALETTE) return (direct_chunk_t){0};
        if(member==DOTR_DUEL_FX_DEFEAT)
            return (direct_chunk_t){"/cd/UI/DUELFX.PVR",&dotr_duel_fx_ranges[member],
                &owner->effects[DOTR_DUEL_FX_SURFACE_DEFEAT],DOTR_DUEL_FX_FILE_BYTES,0,128,64,
                PVR_TXR_SURFACE_ARGB1555,NULL};
        return (direct_chunk_t){"/cd/UI/DUELFX.PVR",&dotr_duel_fx_ranges[member],
            &owner->effects[DOTR_DUEL_FX_SURFACE_CLASH],DOTR_DUEL_FX_FILE_BYTES,
            dotr_duel_fx_destination_offsets[member],256,256,PVR_TXR_SURFACE_PAL8BPP,NULL};
    }
    if(owner->with_banner_font && n==banner_font_chunk(owner)+1)
        return (direct_chunk_t){"/cd/UI/MAPLEPAD.PVR", &controller_extent, &owner->controller,
            controller_extent.stored_bytes, 0, 32, 32, PVR_TXR_SURFACE_ARGB1555, NULL};
    if(owner->with_banner_font && !owner->deck_font && n==banner_font_chunk(owner)+2)
        return (direct_chunk_t){"/cd/UI/LESSON.PVR", &lesson_extent, &owner->lesson,
            lesson_extent.stored_bytes, 0, 256, 256, PVR_TXR_SURFACE_PAL4BPP, NULL};
    if(owner->with_banner_font && n==banner_font_chunk(owner))
        /* DECKFONT preserves the banner cells and adds the detail glyphs.
         * The duel still needs the independent LESSON chunk. */
        return (direct_chunk_t){"/cd/UI/DECKFONT.PVR",&deck_font_extent,&owner->banner_font,
            DOTR_DUEL_BANNER_FONT_BYTES,0,DOTR_DUEL_BANNER_FONT_WIDTH,DOTR_DUEL_BANNER_FONT_HEIGHT,
            PVR_TXR_SURFACE_PAL4BPP,NULL};
    if(n==DUEL_BASE_FIRST_CHUNK+DUEL_BASE_SURFACE)
        return (direct_chunk_t){"/cd/UI/DUELBASE.PVR",&duel_base_ranges[DUEL_BASE_SURFACE],&owner->bases,
            DUEL_BASE_BYTES,0,DUEL_BASE_WIDTH,DUEL_BASE_HEIGHT,PVR_TXR_SURFACE_PAL8BPP,NULL};
    switch(n-DOTR_DUEL_HUD_CHUNKS) {
    case DOTR_DUEL_PANEL_RANGE_COUNT:
        return (direct_chunk_t){"/cd/UI/DUELGUID.PVR",&duel_guide_extent,&owner->guide,
            DUEL_GUIDE_BYTES,0,DUEL_GUIDE_WIDTH,DUEL_GUIDE_HEIGHT,PVR_TXR_SURFACE_PAL4BPP,NULL};
    case DOTR_DUEL_PANEL_DIGITS:
        return (direct_chunk_t){"/cd/UI/DUELPNL.PVR",&dotr_duel_panel_ranges[DOTR_DUEL_PANEL_DIGITS],
            &owner->digits,DOTR_DUEL_PANEL_FILE_BYTES,0,128,64,PVR_TXR_SURFACE_PAL4BPP,NULL};
    case DOTR_DUEL_PANEL_PORTRAITS:
        return (direct_chunk_t){owner->later_portraits?"/cd/UI/DUELPT2.PVR":"/cd/UI/DUELPNL.PVR",
            owner->later_portraits?owner->later_portraits:&dotr_duel_panel_ranges[DOTR_DUEL_PANEL_PORTRAITS],
            &owner->portraits,owner->later_portraits?DOTR_DUEL_LATER_PORTRAIT_BYTES:DOTR_DUEL_PANEL_FILE_BYTES,
            0,128,32,PVR_TXR_SURFACE_ARGB1555,NULL};
    default:
        return (direct_chunk_t){0};
    }
}

static int load_direct(dotr_duel_window_media_t *owner,const direct_chunk_t *chunk) {
#ifdef DOTR_SCENE_BANKS
    if(chunk->hud && owner->assets.practice) {
        /* The VQ book and both halves are contiguous in PRACPAL. Keep the
           lesson palette and the original two-step receipt per surface. */
        pvr_txr_surface_t *surface;
        int rc = dotr_duel_windows_target(&owner->assets,owner->generation,owner->medium,
            chunk->hud->member,chunk->offset,chunk->extent->logical_bytes,&surface);
        if(rc) return rc;
        rc = dotr_ready_texture_whole(&owner->direct,chunk->path,chunk->file_bytes,
                                       chunk->extent,surface,chunk->offset);
        if(rc) return rc;
        return dotr_duel_windows_received(&owner->assets,owner->generation,owner->medium,
            chunk->hud->member,chunk->offset,chunk->extent->logical_bytes);
    }
#endif
    if(!owner->direct.request) {
        pvr_txr_surface_t *surface=chunk->surface;
        if(chunk->hud) {
            const int status=dotr_duel_windows_target(&owner->assets,owner->generation,owner->medium,
                chunk->hud->member,chunk->offset,chunk->extent->logical_bytes,&surface);
            if(status<0) return status;
        } else if(!surface->vram) {
            if(chunk->offset) return -ENODATA;
            if(chunk->extent->stored_bytes != chunk->extent->logical_bytes) {
                pvr_ptr_t *backing = surface == &owner->sparks ? &owner->spark_backing : &owner->radial_backing;
                const int status = dotr_ready_texture_alloc(surface, backing, chunk->width, chunk->height,
                                                            chunk->format, chunk->extent);
                if(status < 0)
                    return status;
            } else if(pvr_txr_surface_alloc(surface, chunk->width, chunk->height, chunk->format,
                                            PVR_TXR_SURFACE_TWIDDLED, false) < 0) {
                return errno ? -errno : -EIO;
            }
        }
        if(chunk->offset>=surface->capacity) return -ERANGE;
        const int status=dotr_ready_texture_begin(&owner->direct,chunk->path,chunk->file_bytes,chunk->extent,
            (uint8_t *)surface->vram+chunk->offset,surface->capacity-chunk->offset);
        return !status || status==-EBUSY ? -EAGAIN : status;
    }
    const int status=dotr_ready_texture_poll(&owner->direct,chunk->extent);
    if(status<0) return status;
    if(chunk->hud)
        return dotr_duel_windows_received(&owner->assets,owner->generation,owner->medium,
            chunk->hud->member,chunk->offset,chunk->extent->logical_bytes);
    return 0;
}

static int advance_chunk(dotr_duel_window_media_t *owner) {
    if(++owner->chunk<media_chunks(owner)) return -EAGAIN;
    free(owner->staging);
    owner->staging=NULL;
    return dotr_duel_windows_ready(&owner->assets,owner->medium);
}


static int load_chunk(dotr_duel_window_media_t *owner, dotr_model_verify_t verify) {
#ifdef DOTR_DUEL_BANKS
    if(owner->with_curse && owner->chunk == curse_first_chunk(owner)) {
        int rc = dotr_scene_bank_step(&owner->writer, &dotr_bank_curse,
            owner->curse, DOTR_DUEL_CURSE_FRAMES, owner->curse_palette, sizeof(owner->curse_palette));
        if(rc) return rc;
        owner->chunk += DOTR_DUEL_CURSE_RANGE_COUNT - 1;
        return advance_chunk(owner);
    }
    if(owner->with_numerals && owner->chunk == numeral_first_chunk(owner)) {
        int rc = dotr_scene_bank_step(&owner->writer, &dotr_bank_numerals,
            &owner->numerals, 1, owner->numeral_palette, sizeof(owner->numeral_palette));
        if(rc) return rc;
        owner->chunk += DOTR_DUEL_NUMERAL_RANGE_COUNT - 1;
        return advance_chunk(owner);
    }
#endif
#ifdef DOTR_SCENE_BANKS
    /* Practice uses a different VQ layout inside PRACPAL, and needs
       the lesson's palette. Only the ordinary windows own all of DUELHUD. */
    if(!owner->chunk && !owner->assets.practice) {
        int rc = dotr_scene_bank_step(&owner->writer, &dotr_bank_windows,
            owner->assets.surfaces, DOTR_DUEL_WINDOWS_SURFACES,
            owner->staging, sizeof(owner->assets.palette));
        if(rc) return rc;
        rc = dotr_duel_windows_palette(&owner->assets, owner->generation, owner->medium,
                                       owner->staging, sizeof(owner->assets.palette));
        if(rc) return rc;
        for(unsigned i = 1; i < DOTR_DUEL_HUD_CHUNKS; ++i) {
            const dotr_duel_hud_chunk_t *part = dotr_duel_hud_chunk(i);
            rc = dotr_duel_windows_received(&owner->assets, owner->generation, owner->medium,
                part->member, part->destination_offset, part->extent.logical_bytes);
            if(rc) return rc;
        }
        owner->chunk = DOTR_DUEL_HUD_CHUNKS - 1;
        return advance_chunk(owner);
    }
#endif
#ifdef DOTR_DUEL_PORTRAIT_ROWS
    if(owner->portrait_part && owner->chunk == DOTR_DUEL_HUD_CHUNKS + DOTR_DUEL_PANEL_PORTRAITS) {
        /* Panel rows come from the live HUD, not the physical actor palette.
           Keep this chunk pending until both direct transfers have verified. */
        const unsigned half = owner->portrait_part - 1;
        const unsigned row = owner->portrait_rows[half];
        dotr_model_extent_t extent = {
            .offset = row * FACE_BYTES, .logical_bytes = FACE_BYTES, .stored_bytes = FACE_BYTES
        };
#ifdef DOTR_TEST_ASSET_HASHES
        memcpy(extent.sha256, portrait_hashes[row], sizeof(extent.sha256));
#endif
        const direct_chunk_t face = {"/cd/UI/DECKFACE.PVR", &extent, &owner->portraits,
            FACE_FILE_BYTES, half * FACE_BYTES, 128, 32, PVR_TXR_SURFACE_ARGB1555, NULL};
        const int status = load_direct(owner, &face);
        if(status)
            return status;
        owner->portrait_part = half ? 0 : 2;
        return half ? advance_chunk(owner) : -EAGAIN;
    }
#endif
    const direct_chunk_t chunk=direct_chunk(owner);
    if(chunk.extent) {
        int status;
#ifdef DOTR_DUEL_BANKS
        const dotr_scene_recipe_t *pair = NULL;
        if(owner->with_glow && owner->chunk == glow_chunk(owner)) {
#ifdef DOTR_DREAMCAST_PRACTICE_BOARDS
            if(owner->glow_member == DOTR_DUEL_GLOW_BOARD0) pair = &dotr_bank_fan;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
            if(owner->glow_member == DOTR_DUEL_GLOW_SEAL_BOARDS) pair = &dotr_bank_seals;
#endif
        }
        if(pair) {
            status = dotr_scene_bank_step(&owner->writer, pair, owner->glow + owner->glow_member,
                                          2, NULL, 0);
            if(!status) ++owner->glow_member;
        } else
#endif
            status = load_direct(owner, &chunk);
        if(status < 0)
            return status;
        if(owner->with_glow && owner->chunk == glow_chunk(owner)) {
            ++owner->glow_member;
#ifndef DOTR_DREAMCAST_PRACTICE_BOARDS
            if(owner->glow_member == DOTR_DUEL_GLOW_BOARD0)
                owner->glow_member = DOTR_DUEL_GLOW_MOTES;
#endif
#ifndef DOTR_DREAMCAST_PRACTICE_C523
            if(owner->glow_member == DOTR_DUEL_GLOW_MOTES)
                ++owner->glow_member;
#endif
            if(owner->glow_member < DOTR_DUEL_GLOW_COUNT + (unsigned)owner->with_activation)
                return -EAGAIN;
        }
        return advance_chunk(owner);
    }
    if(!owner->transfer) {
        int status = start_chunk(owner, verify);
        if(status < 0)
            return status;
    }
    int status = dotr_model_poll(&owner->reader, owner->transfer);
    if(status < 0)
        return status;

    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&owner->reader, owner->transfer, &data, &bytes);
    if(status < 0)
        return status;
    owner->reader_leased = true;
    const int copied = consume_chunk(owner, data, bytes);
    status = release_chunk(owner);
    if(copied < 0 || status < 0) {
        /* A palette or release refusal after acquiring is terminal. Only
         * the file request's pending result is retryable. */
        const int failure = copied < 0 ? copied : status;
        return failure == -EAGAIN ? -EBUSY : failure;
    }
    if(owner->with_sparks && owner->chunk == spark_chunk(owner)) {
        owner->spark_palette_ready = true;
        return -EAGAIN;
    }
    return advance_chunk(owner);
}

int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify) {
    if(!owner)
        return -EINVAL;
    if(owner->closing || !owner->generation)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    int status = -ESTALE;
    if(owner->medium == medium) {
        status = owner->chunk == media_chunks(owner) ?
                 dotr_duel_windows_ready(&owner->assets, medium) : load_chunk(owner, verify);
    }
    if(status < 0 && status != -EAGAIN)
        owner->failure = status;
    return status;
}

int dotr_duel_window_media_acquire(dotr_duel_window_media_t *owner, uint32_t medium,
                                   dotr_duel_window_view_t *view) {
    if(!owner || !view)
        return -EINVAL;
    if(owner->closing || !owner->generation)
        return -ENOENT;
    if(owner->failure)
        return owner->failure;
    if(owner->chunk != media_chunks(owner))
        return -EAGAIN;
    return dotr_duel_windows_acquire(&owner->assets, medium, view);
}

int dotr_duel_window_media_acquire_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         dotr_duel_panel_frame_t *frame) {
    if(!owner || !frame)
        return -EINVAL;
    if(!owner->with_panels)
        return -ENOENT;
    dotr_duel_panel_frame_t next = {0};
    int status = dotr_duel_window_media_acquire(owner, medium, &next.windows);
    if(status < 0)
        return status;
    if(!owner->panel_materials_ready) {
        status = dotr_duel_panel_bind(&owner->panel_materials, &next.windows, &owner->digits,
                                      owner->digit_bank, &owner->portraits, owner->portrait_rows,
                                      &owner->guide, owner->button_bank);
        if(!status && owner->with_bases)
            status = dotr_duel_leader_bind(&owner->base_material, owner->bases.vram,
                                         owner->base_bank, owner->base_filter, owner->base_clamp);
        if(!status && owner->with_banner_font)
            status = dotr_duel_banner_font_bind(&owner->panel_materials, &owner->banner_font,
                                               owner->digit_bank, &owner->controller);
        if(status < 0) {
            dotr_duel_windows_release(&owner->assets, next.windows.generation);
            return status;
        }
        owner->panel_materials_ready = true;
    }
    next.materials = &owner->panel_materials;
    next.bases = owner->with_bases ? &owner->base_material : NULL;
    next.effects = owner->with_effects ? owner->effects : NULL;
    next.curse = owner->with_curse ? owner->curse : NULL;
    next.numerals = owner->with_numerals ? &owner->numerals : NULL;
    next.sparks = owner->with_sparks ? &owner->sparks : NULL;
    next.glow = owner->with_glow ? owner->glow : NULL;
    next.bolts = owner->with_bolts ? &owner->bolts : NULL;
    next.hit = owner->with_hit ? &owner->hit : NULL;
    next.activation_ring = owner->with_activation ? &owner->activation_ring : NULL;
    *frame = next;
    return 0;
}

int dotr_duel_window_media_record_panels(dotr_duel_window_media_t *owner, uint32_t medium,
                                         void *packets, size_t capacity, size_t *written,
                                         dotr_duel_panel_frame_t *frame,
                                         dotr_duel_player_panels_t *capture) {
    if(!owner || !capture || !packets || !written || !frame || *written > capacity ||
       (((uintptr_t)packets | *written) & 31u))
        return -EINVAL;
    if(!dotr_duel_player_panels_mode_draw())
        return 0;
    dotr_duel_panel_frame_t next;
    int status = dotr_duel_window_media_acquire_panels(owner, medium, &next);
    if(status < 0)
        return status;
    dotr_duel_player_panels_t captured;
    status = dotr_duel_capture_player_panels(&captured);
    if(status > 0) {
        status = dotr_duel_panel_append(next.materials, &captured, packets, capacity, written);
        if(!status) {
            *frame = next;
            *capture = captured;
            return 1;
        }
    }
    dotr_duel_windows_release(&owner->assets, next.windows.generation);
    return status;
}

int dotr_duel_window_media_activate_panels(dotr_duel_window_media_t *owner,
                                          const dotr_duel_panel_frame_t *frame) {
    if(!owner || !frame || !owner->with_panels || frame->materials != &owner->panel_materials ||
       frame->bases != (owner->with_bases ? &owner->base_material : NULL) ||
       frame->effects != (owner->with_effects ? owner->effects : NULL) ||
       frame->curse != (owner->with_curse ? owner->curse : NULL) ||
       frame->numerals != (owner->with_numerals ? &owner->numerals : NULL) ||
       frame->sparks != (owner->with_sparks ? &owner->sparks : NULL) ||
       frame->glow != (owner->with_glow ? owner->glow : NULL) ||
       frame->bolts != (owner->with_bolts ? &owner->bolts : NULL) ||
       frame->hit != (owner->with_hit ? &owner->hit : NULL) ||
       frame->activation_ring != (owner->with_activation ? &owner->activation_ring : NULL))
        return -EINVAL;
    int status = dotr_duel_windows_activate(&owner->assets, frame->windows.generation);
    if(status < 0 || owner->panel_palettes_active)
        return status;
    if(pvr_set_pal_entries(owner->digit_bank * 16, owner->digit_palette, 16) < 0 ||
       pvr_set_pal_entries(owner->button_bank * 16, duel_guide_button_palette, 16) < 0 ||
       (owner->with_bases && pvr_set_pal_entries(owner->base_bank * 256, owner->base_palette, 256) < 0) ||
       (owner->with_effects &&
        pvr_set_pal_entries(DOTR_DUEL_FX_PALETTE_BANK * 256 + DOTR_DUEL_FX_PALETTE_FIRST,
                            owner->effect_palette, DOTR_DUEL_FX_PALETTE_COUNT) < 0) ||
       (owner->with_curse &&
        pvr_set_pal_entries(DOTR_DUEL_FX_PALETTE_BANK * 256 + DOTR_DUEL_CURSE_PALETTE_FIRST,
                            owner->curse_palette, DOTR_DUEL_CURSE_PALETTE_COUNT) < 0) ||
       (owner->with_numerals &&
        pvr_set_pal_entries(DOTR_DUEL_NUMERAL_PALETTE_BANK * 16, owner->numeral_palette, 16) < 0) ||
       (owner->with_sparks &&
        pvr_set_pal_entries(DOTR_DUEL_FX_PALETTE_BANK * 256 + DOTR_DUEL_SPARK_PALETTE_FIRST,
                            owner->spark_palette, DOTR_DUEL_SPARK_PALETTE_COUNT) < 0))
        return errno ? -errno : -EIO;
    owner->spark_tint = owner->slash_tint = 0;
    owner->positive_numeral_active = false;
    owner->panel_palettes_active = true;
    return 0;
}

enum { SLASH_FIRST = 81, SLASH_COUNT = 31 };
_Static_assert(SLASH_FIRST == (unsigned)DOTR_DUEL_CURSE_PALETTE_FIRST &&
               SLASH_COUNT == (unsigned)DOTR_DUEL_SPARK_COLORS &&
               SLASH_COUNT <= (unsigned)DOTR_DUEL_CURSE_COLORS, "shared effect palette range");

static unsigned tint_channel(unsigned texel, unsigned color) {
    const unsigned value = texel * color >> 7;
    return value > 255 ? 255 : value;
}

/* Reserve zero for the original ramp. Tinted black needs a distinct key. */
static uint32_t tint_key(unsigned r, unsigned g, unsigned b) {
    return 0x01000000u | r << 16 | g << 8 | b;
}

static int write_effect_tint(const dotr_duel_window_media_t *owner, unsigned start,
                             unsigned r, unsigned g, unsigned b) {
    uint32_t entries[SLASH_COUNT];
    for(unsigned i = 0; i < SLASH_COUNT; ++i) {
        const uint32_t src = owner->effect_palette[2 + i];
        const unsigned red = tint_channel((src >> 16) & 255, r);
        const unsigned green = tint_channel((src >> 8) & 255, g);
        const unsigned blue = tint_channel(src & 255, b);
        entries[i] = (src & 0xff000000) | red << 16 | green << 8 | blue;
    }
    return pvr_set_pal_entries(start, entries, SLASH_COUNT) < 0 ? (errno ? -errno : -EIO) : 0;
}

static int apply_tint(const dotr_duel_window_media_t *owner, unsigned start,
                      const uint32_t *original, uint32_t key, uint32_t *current) {
    if(*current == key)
        return 0;
    int status = 0;
    if(key)
        status = write_effect_tint(owner, start, (key >> 16) & 255, (key >> 8) & 255, key & 255);
    else if(original && pvr_set_pal_entries(start, original, SLASH_COUNT) < 0)
        status = errno ? -errno : -EIO;
    /* An uncertain write cannot stand in for either the old or new ramp. */
    *current = status < 0 ? UINT32_MAX : key;
    return status;
}

int dotr_duel_window_media_activate_effect_palette(dotr_duel_window_media_t *owner,
                                                    const dotr_duel_effect_palette_t *palette) {
    if(!owner || !palette)
        return -EINVAL;
    if((palette->slash || palette->terrain_tint) && (!owner->with_glow || !owner->panel_palettes_active))
        return -ENOTSUP;
    if(palette->activation_tint && (!owner->with_activation || !owner->panel_palettes_active ||
                                    palette->slash || palette->curse || palette->terrain_tint ||
                                    palette->bolt_tint || palette->crush_tint))
        return -ENOTSUP;
    if(palette->reveal_tint && (!owner->with_glow || !owner->panel_palettes_active ||
                                palette->slash || palette->curse || palette->terrain_tint ||
                                palette->bolt_tint || palette->crush_tint || palette->activation_tint))
        return -ENOTSUP;
    if((palette->slash && (palette->curse || palette->terrain_tint || palette->bolt_tint || palette->crush_tint)) ||
       (palette->bolt_tint && (!owner->with_bolts || !owner->panel_palettes_active || palette->terrain_tint)) ||
       (palette->crush_tint && (!owner->with_hit || !owner->with_sparks || !owner->panel_palettes_active ||
                              palette->terrain_tint || palette->bolt_tint || palette->curse)))
        return -ENOTSUP;
    if(palette->wave_tint && (!owner->with_glow || !owner->with_sparks || !owner->panel_palettes_active ||
                              palette->terrain_tint || palette->bolt_tint || palette->crush_tint ||
                              palette->activation_tint || palette->reveal_tint || palette->slash || palette->curse))
        return -ENOTSUP;
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    if(palette->seal && (palette->seal > 2 || !owner->with_activation || !owner->with_sparks ||
                         !owner->panel_palettes_active || palette->slash || palette->curse ||
                         palette->terrain_tint || palette->bolt_tint || palette->crush_tint ||
                         palette->activation_tint || palette->reveal_tint || palette->wave_tint))
        return -ENOTSUP;
#endif
#ifdef DOTR_DREAMCAST_PRACTICE_HOMING
    if(palette->positive_numeral != owner->positive_numeral_active) {
        if(!owner->with_numerals || !owner->panel_palettes_active) return -ENOTSUP;
        /* The existing 16 glyph indices are sorted from the source CLUT.
         * Retain the cold red palette; generate green from untinted colors. */
        static const uint8_t indices[]={0,1,2,3,11,12,14,15,16,17,19,20,21,23,25,27};
        uint32_t entries[16];
        if(palette->positive_numeral) for(unsigned i=0;i<16;i++) {
            uint32_t c=owner->effect_palette[indices[i]];
            entries[i]=(c&0xff000000u) | tint_channel((c>>16)&255,0x60)<<16 |
                tint_channel((c>>8)&255,0xb0)<<8 | tint_channel(c&255,0x70);
        }
        if(pvr_set_pal_entries(DOTR_DUEL_NUMERAL_PALETTE_BANK*16,
                               palette->positive_numeral ? entries : owner->numeral_palette,16)<0)
            return errno ? -errno : -EIO;
        owner->positive_numeral_active=palette->positive_numeral;
    }
#endif
    /* The two ranges can change independently. Match the actual RGB, not
     * just the effect ID: C611 can change channels on adjacent frames. */
    uint32_t spark = 0, slash = 0;
    if(palette->wave_tint)
        spark = tint_key(palette->rgb[0], palette->rgb[1], palette->rgb[2]);
    else if(palette->terrain_tint)
        spark = tint_key(0x60, 0xd0, 0x70);
    else if(palette->reveal_tint)
        spark = tint_key(0x60, 0x70, 0xd0);
    else if(palette->bolt_tint)
        spark = tint_key(0xa0, 0xa0, 0x60);
    else if(palette->crush_tint)
        spark = tint_key(0x90, 0x70, 0x40);
    else if(palette->activation_tint) {
        spark = tint_key(0x80, 0x80, 0xe0);
        slash = tint_key(0xe0, 0xe0, 0x80);
    }
    if(palette->slash)
        slash = tint_key(palette->rgb[0], palette->rgb[1], palette->rgb[2]);
#ifdef DOTR_DREAMCAST_PRACTICE_SEALS
    if(palette->seal) {
        const bool gold = palette->seal == 1;
        spark = gold ? tint_key(224, 224, 144) : tint_key(128, 224, 224);
        slash = gold ? tint_key(192, 192, 128) : tint_key(128, 224, 224);
    }
#endif
    const unsigned base = DOTR_DUEL_FX_PALETTE_BANK * 256;
    int status = apply_tint(owner, base + DOTR_DUEL_SPARK_PALETTE_FIRST,
                            owner->spark_palette, spark, &owner->spark_tint);
    if(status < 0)
        return status;
    return apply_tint(owner, base + SLASH_FIRST, owner->with_curse ? owner->curse_palette : NULL,
                      slash, &owner->slash_tint);
}

int dotr_duel_window_media_close(dotr_duel_window_media_t *owner) {
    if(!owner)
        return -EINVAL;
    owner->closing = true;
#ifdef DOTR_SCENE_BANKS
    const int bank_status = dotr_scene_bank_drain(&owner->writer);
    if(bank_status) return bank_status;
#endif
    const int drained = dotr_ready_texture_drain(&owner->direct);
    if(drained < 0)
        return drained;
    if(owner->reader_leased) {
        const int status = release_chunk(owner);
        if(status < 0)
            return status;
    } else if(owner->transfer) {
        if(!owner->cancel_requested) {
            const int status = dotr_model_cancel(&owner->reader, owner->transfer);
            if(status < 0 && status != -EALREADY)
                return status;
            owner->cancel_requested = true;
        }
        const int status = dotr_model_discard(&owner->reader, owner->transfer);
        if(status < 0)
            return status == -EBUSY ? -EAGAIN : status;
        owner->transfer = 0;
    }
    free(owner->staging);
    owner->staging = NULL;
    const int status = dotr_duel_windows_close(&owner->assets);
    if(status == 0) {
        pvr_txr_surface_release(&owner->digits);
        pvr_txr_surface_release(&owner->portraits);
        pvr_txr_surface_release(&owner->guide);
        pvr_txr_surface_release(&owner->bases);
        pvr_txr_surface_release(&owner->banner_font);
        pvr_txr_surface_release(&owner->controller);
        pvr_txr_surface_release(&owner->lesson);
        for(unsigned i = 0; i < DOTR_DUEL_FX_SURFACE_COUNT; ++i)
            pvr_txr_surface_release(&owner->effects[i]);
        for(unsigned i = 0; i < DOTR_DUEL_CURSE_FRAMES; ++i)
            pvr_txr_surface_release(&owner->curse[i]);
        pvr_txr_surface_release(&owner->numerals);
        dotr_ready_texture_release(&owner->sparks, &owner->spark_backing);
        pvr_txr_surface_release(&owner->bolts);
        pvr_txr_surface_release(&owner->hit);
        pvr_txr_surface_release(&owner->activation_ring);
        owner->with_activation = owner->positive_numeral_active = false;
        owner->spark_tint = owner->slash_tint = 0;
        for(unsigned i = 0; i < DOTR_DUEL_GLOW_COUNT; ++i)
            pvr_txr_surface_release(&owner->glow[i]);
        if(owner->radial_backing) {
            pvr_mem_free(owner->radial_backing);
            owner->radial_backing = NULL;
        }
        owner->spark_palette_ready = false;
        owner->glow_member = 0;
        owner->with_panels = false;
        owner->with_bases = false;
        owner->with_banner_font = false;
        owner->deck_font = false;
        owner->portrait_part = 0;
        owner->later_portraits = NULL;
        owner->with_effects = owner->with_clash_atlas = false;
        owner->with_curse = false;
        owner->with_numerals = false;
        owner->with_sparks = false;
        owner->with_hit = owner->with_bolts = false;
        owner->with_glow = false;
        owner->panel_palettes_active = false;
        owner->panel_materials_ready = false;
        owner->generation = 0;
        owner->failure = 0;
        owner->closing = owner->cancel_requested = false;
    }
    return status;
}
