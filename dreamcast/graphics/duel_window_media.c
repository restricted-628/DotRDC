#include "duel_window_media.h"
#include "duel_banner_font_asset.h"
#include "hud_controller.generated.h"
#include "duel_panel_ranges.h"
#include "duel_fx_ranges.h"
#include "duel_curse_ranges.h"
#include "duel_numeral_ranges.h"
#include "duel_spark_ranges.h"
#include "duel_glow_ranges.h"
#include "duel_bolt_range.h"
#include "duel_hit_range.h"

_Static_assert(DOTR_DUEL_SPARK_COLORS == DOTR_DUEL_SPARK_PALETTE_COUNT, "spark palette span");
#include "duel_later_portraits.h"
#include "duel_guide_assets.inc"
#include "duel_guide_extent.inc"
#include "duel_base_ranges.inc"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static const char duel_guide_path[] = "UI/DUELGUID.PVR";
static const char duel_base_path[] = "UI/DUELBASE.PVR";
static const char duel_font_path[] = "UI/DUELFONT.PVR";
static const int16_t practice_portrait_rows[2] = {60, 0};
_Static_assert((unsigned)DOTR_DUEL_PANEL_STAGING_BYTES <= (unsigned)DOTR_DUEL_HUD_STAGING_BYTES,
               "one scratch serves both named HUD files");
_Static_assert((unsigned)DUEL_GUIDE_BYTES <= (unsigned)DOTR_DUEL_HUD_STAGING_BYTES,
               "guide reuses the existing HUD staging allocation");
_Static_assert((unsigned)DOTR_DUEL_BANNER_FONT_BYTES <= (unsigned)DOTR_DUEL_HUD_STAGING_BYTES,
               "banner font reuses the existing HUD staging allocation");
_Static_assert(sizeof(((dotr_duel_window_media_t *)0)->digit_palette) ==
               DOTR_DUEL_PANEL_PALETTE_BYTES, "digit palette size");
_Static_assert((unsigned)DOTR_DUEL_FX_STAGING_BYTES <= (unsigned)DOTR_DUEL_HUD_STAGING_BYTES,
               "effects reuse the existing HUD staging allocation");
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
    void *staging = aligned_alloc(32, DOTR_DUEL_HUD_STAGING_BYTES);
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
                                         const int16_t portrait_rows[2]) {
    if(!portrait_rows || first_bank > 2 || digit_bank > 63 || button_bank > 63 ||
       digit_bank == button_bank || button_bank / 16 == first_bank ||
       button_bank / 16 == first_bank + 1 ||
       digit_bank / 16 == first_bank || digit_bank / 16 == first_bank + 1)
        return -EINVAL;
    const dotr_model_extent_t *later = NULL;
    if(memcmp(portrait_rows, practice_portrait_rows, sizeof(practice_portrait_rows))) {
        for(unsigned i = 0; i < sizeof(dotr_duel_later_portraits) / sizeof(*dotr_duel_later_portraits); ++i) {
            if(!memcmp(portrait_rows, dotr_duel_later_portraits[i].rows, sizeof(practice_portrait_rows))) {
                later = &dotr_duel_later_portraits[i].extent;
                break;
            }
        }
        if(!later)
            return -ENOENT;
    }
    int status = dotr_duel_window_media_begin(owner, medium, first_bank);
    if(!status) {
        owner->with_panels = true;
        owner->digit_bank = digit_bank;
        owner->button_bank = button_bank;
        memcpy(owner->portrait_rows, portrait_rows, sizeof(owner->portrait_rows));
        owner->later_portraits = later;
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
    if(owner->with_effects && bank == DOTR_DUEL_FX_PALETTE_BANK)
        return -EINVAL;
    owner->with_bases = true;
    owner->base_bank = bank;
    owner->base_filter = filter;
    owner->base_clamp = clamp;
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

static unsigned effects_first_chunk(const dotr_duel_window_media_t *owner) {
    return banner_font_chunk(owner) + owner->with_banner_font;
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

static int release_chunk(dotr_duel_window_media_t *owner) {
    const int status = dotr_model_release(&owner->reader, owner->transfer);
    if(!status) {
        owner->transfer = 0;
        owner->reader_leased = false;
    }
    return status;
}

static int start_chunk(dotr_duel_window_media_t *owner, dotr_model_verify_t verify) {
    if(owner->with_hit && owner->chunk == hit_chunk(owner))
        return dotr_model_begin(&owner->reader, dotr_duel_hit_path, DOTR_DUEL_HIT_BYTES,
                                &dotr_duel_hit_extent, owner->staging, DOTR_DUEL_HUD_STAGING_BYTES,
                                verify, &owner->transfer);
    if(owner->with_bolts && owner->chunk == bolt_chunk(owner))
        return dotr_model_begin(&owner->reader, dotr_duel_bolt_path, DOTR_DUEL_BOLT_BYTES,
                                &dotr_duel_bolt_extent, owner->staging, DOTR_DUEL_HUD_STAGING_BYTES,
                                verify, &owner->transfer);
    if(owner->with_glow && owner->chunk == glow_chunk(owner))
        return dotr_model_begin(&owner->reader, dotr_duel_glow_path, DOTR_DUEL_GLOW_FILE_BYTES,
                                &dotr_duel_glow_extent, owner->staging, DOTR_DUEL_HUD_STAGING_BYTES,
                                verify, &owner->transfer);
    if(owner->with_sparks && owner->chunk == spark_chunk(owner))
        return dotr_model_begin(&owner->reader, dotr_duel_spark_path, DOTR_DUEL_SPARK_FILE_BYTES,
                                &dotr_duel_spark_extent, owner->staging, DOTR_DUEL_HUD_STAGING_BYTES,
                                verify, &owner->transfer);
    if(owner->with_numerals && owner->chunk >= numeral_first_chunk(owner)) {
        unsigned member = owner->chunk - numeral_first_chunk(owner);
        return dotr_model_begin(&owner->reader, dotr_duel_numeral_path, DOTR_DUEL_NUMERAL_FILE_BYTES,
                                &dotr_duel_numeral_ranges[member], owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    }
    if(owner->with_curse && owner->chunk >= curse_first_chunk(owner)) {
        unsigned member = owner->chunk - curse_first_chunk(owner);
        return dotr_model_begin(&owner->reader, dotr_duel_curse_path, DOTR_DUEL_CURSE_FILE_BYTES,
                                &dotr_duel_curse_ranges[member], owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    }
    if(owner->with_effects && owner->chunk >= effects_first_chunk(owner)) {
        const unsigned member = effect_member(owner);
        return dotr_model_begin(&owner->reader, dotr_duel_fx_path, DOTR_DUEL_FX_FILE_BYTES,
                                &dotr_duel_fx_ranges[member], owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    }
    if(owner->chunk < DOTR_DUEL_HUD_CHUNKS)
        return dotr_duel_hud_begin(&owner->reader, owner->chunk, owner->staging,
                                   DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    if(owner->with_banner_font && owner->chunk == banner_font_chunk(owner))
        return dotr_model_begin(&owner->reader, duel_font_path, DOTR_DUEL_BANNER_FONT_BYTES,
                                &dotr_duel_banner_font_extent, owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    if(owner->chunk >= DUEL_BASE_FIRST_CHUNK)
        return dotr_model_begin(&owner->reader, duel_base_path, DUEL_BASE_BYTES,
                                &duel_base_ranges[owner->chunk - DUEL_BASE_FIRST_CHUNK],
                                owner->staging, DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    const unsigned member = owner->chunk - DOTR_DUEL_HUD_CHUNKS;
    if(member == DOTR_DUEL_PANEL_RANGE_COUNT)
        return dotr_model_begin(&owner->reader, duel_guide_path, DUEL_GUIDE_BYTES,
                                &duel_guide_extent, owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    if(member == DOTR_DUEL_PANEL_PORTRAITS && owner->later_portraits)
        return dotr_model_begin(&owner->reader, dotr_duel_later_portrait_path, DOTR_DUEL_LATER_PORTRAIT_BYTES,
                                owner->later_portraits, owner->staging,
                                DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
    return dotr_model_begin(&owner->reader, dotr_duel_panel_path, DOTR_DUEL_PANEL_FILE_BYTES,
                            &dotr_duel_panel_ranges[member], owner->staging,
                            DOTR_DUEL_HUD_STAGING_BYTES, verify, &owner->transfer);
}

static int upload_panel_surface(pvr_txr_surface_t *surface, unsigned width, unsigned height,
                                pvr_txr_surface_format_t format, const void *data, size_t bytes) {
    if(pvr_txr_surface_alloc(surface, width, height, format, PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    if(pvr_txr_surface_upload(surface, data, bytes, PVR_TXR_TRANSFER_CPU) < 0)
        return errno ? -errno : -EIO;
    return 0;
}

static int consume_panel(dotr_duel_window_media_t *owner, unsigned member, const void *data,
                         size_t bytes) {
    if(member == DOTR_DUEL_PANEL_RANGE_COUNT)
        return upload_panel_surface(&owner->guide, DUEL_GUIDE_WIDTH, DUEL_GUIDE_HEIGHT,
                                    PVR_TXR_SURFACE_PAL4BPP, data, bytes);
    if(member == DOTR_DUEL_PANEL_PALETTE) {
        memcpy(owner->digit_palette, data, DOTR_DUEL_PANEL_PALETTE_BYTES);
        return 0;
    }
    if(member == DOTR_DUEL_PANEL_DIGITS)
        return upload_panel_surface(&owner->digits, 128, 64, PVR_TXR_SURFACE_PAL4BPP, data, bytes);
    return upload_panel_surface(&owner->portraits, 128, 32, PVR_TXR_SURFACE_ARGB1555, data, bytes);
}

static int consume_effect(dotr_duel_window_media_t *owner, unsigned member,
                          const void *data, size_t bytes) {
    if(bytes != dotr_duel_fx_ranges[member].logical_bytes)
        return -EBADMSG;
    if(member == DOTR_DUEL_FX_PALETTE) {
        memcpy(owner->effect_palette, data, sizeof(owner->effect_palette));
        return 0;
    }
    if(member == DOTR_DUEL_FX_DEFEAT)
        return upload_panel_surface(&owner->effects[DOTR_DUEL_FX_SURFACE_DEFEAT],
                                    128, 64, PVR_TXR_SURFACE_ARGB1555, data, bytes);

    pvr_txr_surface_t *clash = &owner->effects[DOTR_DUEL_FX_SURFACE_CLASH];
    if(member == DOTR_DUEL_FX_CLASH_0 &&
       pvr_txr_surface_alloc(clash, 256, 256, PVR_TXR_SURFACE_PAL8BPP,
                             PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    if(pvr_txr_surface_upload_part(clash, dotr_duel_fx_destination_offsets[member], data,
                                  bytes, PVR_TXR_TRANSFER_CPU) < 0)
        return errno ? -errno : -EIO;
    return 0;
}

static int consume_chunk(dotr_duel_window_media_t *owner, const void *data, size_t bytes) {
    if(owner->with_hit && owner->chunk == hit_chunk(owner)) {
        if(bytes != DOTR_DUEL_HIT_BYTES)
            return -EBADMSG;
        return upload_panel_surface(&owner->hit, DOTR_DUEL_HIT_SIZE, DOTR_DUEL_HIT_SIZE,
                                    PVR_TXR_SURFACE_PAL8BPP, data, bytes);
    }
    if(owner->with_bolts && owner->chunk == bolt_chunk(owner)) {
        if(bytes != DOTR_DUEL_BOLT_BYTES)
            return -EBADMSG;
        return upload_panel_surface(&owner->bolts, DOTR_DUEL_BOLT_SIZE, DOTR_DUEL_BOLT_SIZE,
                                    PVR_TXR_SURFACE_PAL8BPP, data, bytes);
    }
    if(owner->with_glow && owner->chunk == glow_chunk(owner)) {
        if(bytes != DOTR_DUEL_GLOW_FILE_BYTES)
            return -EBADMSG;
        static const struct { unsigned width, height, offset; } layout[] = {
            [DOTR_DUEL_GLOW_ROTATED] = {64, 64, 0},
            [DOTR_DUEL_GLOW_RING] = {32, 64, 4096},
            [DOTR_DUEL_GLOW_RADIAL] = {32, 32, 6144},
            [DOTR_DUEL_GLOW_SLASH] = {64, 64, 7168},
        };
        for(unsigned i = 0; i < DOTR_DUEL_GLOW_COUNT; ++i) {
            const int status = upload_panel_surface(&owner->glow[i], layout[i].width, layout[i].height,
                                PVR_TXR_SURFACE_PAL8BPP, (const uint8_t *)data + layout[i].offset,
                                layout[i].width * layout[i].height);
            if(status < 0)
                return status;
        }
        if(owner->with_activation) {
            /* The second activation tint uses the identical ring image.
             * Remap only its 31 tintable entries into the retired slash range. */
            enum { RING_BYTES = 32 * 64 };
            _Static_assert(DOTR_DUEL_GLOW_FILE_BYTES + RING_BYTES <= DOTR_DUEL_HUD_STAGING_BYTES,
                           "activation remap fits the existing aligned scratch");
            uint8_t *ring = (uint8_t *)owner->staging + bytes;
            const uint8_t *base = (const uint8_t *)data + layout[DOTR_DUEL_GLOW_RING].offset;
            for(unsigned i = 0; i < RING_BYTES; ++i) {
                const unsigned index = base[i];
                ring[i] = index < DOTR_DUEL_SPARK_PALETTE_FIRST ? index :
                    index - DOTR_DUEL_SPARK_PALETTE_FIRST + DOTR_DUEL_CURSE_PALETTE_FIRST;
            }
            return upload_panel_surface(&owner->activation_ring, 32, 64,
                                        PVR_TXR_SURFACE_PAL8BPP, ring, RING_BYTES);
        }
        return 0;
    }
    if(owner->with_sparks && owner->chunk == spark_chunk(owner)) {
        if(bytes != DOTR_DUEL_SPARK_FILE_BYTES)
            return -EBADMSG;
        const int status = upload_panel_surface(&owner->sparks, DOTR_DUEL_SPARK_SIZE, DOTR_DUEL_SPARK_SIZE,
                            PVR_TXR_SURFACE_PAL8BPP, (const uint8_t *)data + DOTR_DUEL_SPARK_OFFSET,
                            DOTR_DUEL_SPARK_BYTES);
        if(!status)
            memcpy(owner->spark_palette, data, sizeof(owner->spark_palette));
        return status;
    }
    if(owner->with_numerals && owner->chunk >= numeral_first_chunk(owner)) {
        unsigned member = owner->chunk - numeral_first_chunk(owner);
        if(bytes != dotr_duel_numeral_ranges[member].logical_bytes)
            return -EBADMSG;
        if(member == DOTR_DUEL_NUMERAL_PALETTE) {
            memcpy(owner->numeral_palette, data, sizeof(owner->numeral_palette));
            return 0;
        }
        return upload_panel_surface(&owner->numerals, DOTR_DUEL_NUMERAL_WIDTH, DOTR_DUEL_NUMERAL_HEIGHT,
                                    PVR_TXR_SURFACE_PAL4BPP, data, bytes);
    }
    if(owner->with_curse && owner->chunk >= curse_first_chunk(owner)) {
        unsigned member = owner->chunk - curse_first_chunk(owner);
        if(bytes != dotr_duel_curse_ranges[member].logical_bytes)
            return -EBADMSG;
        if(member == DOTR_DUEL_CURSE_PALETTE) {
            memcpy(owner->curse_palette, data, sizeof(owner->curse_palette));
            return 0;
        }
        return upload_panel_surface(&owner->curse[member - DOTR_DUEL_CURSE_FRAME_0],
                                    32, 64, PVR_TXR_SURFACE_PAL8BPP, data, bytes);
    }
    if(owner->with_effects && owner->chunk >= effects_first_chunk(owner))
        return consume_effect(owner, effect_member(owner), data, bytes);
    if(owner->with_banner_font && owner->chunk == banner_font_chunk(owner)) {
        int status = upload_panel_surface(&owner->banner_font, DOTR_DUEL_BANNER_FONT_WIDTH,
                                          DOTR_DUEL_BANNER_FONT_HEIGHT, PVR_TXR_SURFACE_PAL4BPP, data, bytes);
        return status ? status : upload_panel_surface(&owner->controller, 32, 32,
                                            PVR_TXR_SURFACE_ARGB1555, dotr_hud_controller_pixels,
                                            sizeof(dotr_hud_controller_pixels));
    }
    if(owner->chunk == DUEL_BASE_FIRST_CHUNK + DUEL_BASE_PALETTE) {
        if(bytes != sizeof(owner->base_palette))
            return -EBADMSG;
        memcpy(owner->base_palette, data, bytes);
        return 0;
    }
    if(owner->chunk == DUEL_BASE_FIRST_CHUNK + DUEL_BASE_SURFACE)
        return upload_panel_surface(&owner->bases, DUEL_BASE_WIDTH, DUEL_BASE_HEIGHT,
                                    PVR_TXR_SURFACE_PAL8BPP, data, bytes);
    if(owner->chunk >= DOTR_DUEL_HUD_CHUNKS)
        return consume_panel(owner, owner->chunk - DOTR_DUEL_HUD_CHUNKS, data, bytes);
    const dotr_duel_hud_chunk_t *chunk = dotr_duel_hud_chunk(owner->chunk);
    return dotr_duel_windows_write(&owner->assets, owner->generation, owner->medium,
                                   chunk->member, chunk->destination_offset, data, bytes);
}

static int load_chunk(dotr_duel_window_media_t *owner, dotr_model_verify_t verify) {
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
        /* An upload or release refusal after acquiring is terminal. Only
         * the file request's pending result is retryable. */
        const int failure = copied < 0 ? copied : status;
        return failure == -EAGAIN ? -EBUSY : failure;
    }
    if(++owner->chunk < media_chunks(owner))
        return -EAGAIN;
    free(owner->staging);
    owner->staging = NULL;
    return dotr_duel_windows_ready(&owner->assets, owner->medium);
}

int dotr_duel_window_media_poll(dotr_duel_window_media_t *owner, uint32_t medium,
                                dotr_model_verify_t verify) {
    if(!owner || !verify)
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
    owner->panel_palettes_active = true;
    return 0;
}

enum { SLASH_FIRST = 81, SLASH_COUNT = 31 };
_Static_assert(SLASH_FIRST == DOTR_DUEL_CURSE_PALETTE_FIRST &&
               SLASH_COUNT <= DOTR_DUEL_CURSE_COLORS, "shared effect palette range");

static unsigned tint_channel(unsigned texel, unsigned color) {
    const unsigned value = texel * color >> 7;
    return value > 255 ? 255 : value;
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
    const unsigned base = DOTR_DUEL_FX_PALETTE_BANK * 256;
    if(owner->terrain_palette_active != palette->terrain_tint ||
       owner->bolt_palette_active != palette->bolt_tint ||
       owner->crush_palette_active != palette->crush_tint ||
       owner->activation_palette_active != palette->activation_tint ||
       owner->reveal_palette_active != palette->reveal_tint) {
        /* The selected manager keeps terrain, clash and curse in separate
         * cohorts. Switch the retained frame's shared tint after retirement. */
        const unsigned start = base + DOTR_DUEL_SPARK_PALETTE_FIRST;
        int status = 0;
        if(palette->terrain_tint)
            status = write_effect_tint(owner, start, 0x60, 0xd0, 0x70);
        else if(palette->reveal_tint)
            status = write_effect_tint(owner, start, 0x60, 0x70, 0xd0);
        else if(palette->bolt_tint)
            status = write_effect_tint(owner, start, 0xa0, 0xa0, 0x60);
        else if(palette->crush_tint)
            status = write_effect_tint(owner, start, 0x90, 0x70, 0x40);
        else if(palette->activation_tint)
            status = write_effect_tint(owner, start, 0x80, 0x80, 0xe0);
        else if(pvr_set_pal_entries(start, owner->spark_palette, DOTR_DUEL_SPARK_COLORS) < 0)
            status = errno ? -errno : -EIO;
        if(status < 0)
            return status;
        owner->terrain_palette_active = palette->terrain_tint;
        owner->bolt_palette_active = palette->bolt_tint;
        owner->crush_palette_active = palette->crush_tint;
        owner->reveal_palette_active = palette->reveal_tint;
        owner->activation_palette_active = palette->activation_tint;
    }
    const unsigned start = base + SLASH_FIRST;
    if(palette->activation_tint || palette->slash) {
        const int status = palette->activation_tint ? write_effect_tint(owner, start, 0xe0, 0xe0, 0x80) :
                           write_effect_tint(owner, start, palette->rgb[0], palette->rgb[1], palette->rgb[2]);
        if(status < 0)
            return status;
    } else if(owner->slash_palette_active && owner->with_curse &&
              pvr_set_pal_entries(start, owner->curse_palette, SLASH_COUNT) < 0) {
        return errno ? -errno : -EIO;
    }
    owner->slash_palette_active = palette->slash || palette->activation_tint;
    return 0;
}

int dotr_duel_window_media_close(dotr_duel_window_media_t *owner) {
    if(!owner)
        return -EINVAL;
    owner->closing = true;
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
        for(unsigned i = 0; i < DOTR_DUEL_FX_SURFACE_COUNT; ++i)
            pvr_txr_surface_release(&owner->effects[i]);
        for(unsigned i = 0; i < DOTR_DUEL_CURSE_FRAMES; ++i)
            pvr_txr_surface_release(&owner->curse[i]);
        pvr_txr_surface_release(&owner->numerals);
        pvr_txr_surface_release(&owner->sparks);
        pvr_txr_surface_release(&owner->bolts);
        pvr_txr_surface_release(&owner->hit);
        pvr_txr_surface_release(&owner->activation_ring);
        owner->with_activation = owner->activation_palette_active = owner->reveal_palette_active = false;
        for(unsigned i = 0; i < DOTR_DUEL_GLOW_COUNT; ++i)
            pvr_txr_surface_release(&owner->glow[i]);
        owner->with_panels = false;
        owner->with_bases = false;
        owner->with_banner_font = false;
        owner->with_effects = owner->with_clash_atlas = false;
        owner->with_curse = false;
        owner->with_numerals = false;
        owner->with_sparks = false;
        owner->with_hit = owner->with_bolts = owner->bolt_palette_active = owner->crush_palette_active = false;
        owner->with_glow = owner->slash_palette_active = owner->terrain_palette_active = false;
        owner->panel_palettes_active = false;
        owner->panel_materials_ready = false;
        owner->generation = 0;
        owner->failure = 0;
        owner->closing = owner->cancel_requested = false;
    }
    return status;
}
