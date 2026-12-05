#include "practice_c612.h"
#include "duel_fx_ranges.h"
#include "duel_hit_range.h"
#include "duel_spark_ranges.h"

#include <errno.h>
#include <float.h>
#include <math.h>
#include <string.h>

static dotr_practice_c612_t *active;

static bool expected_atlas(const pvr_txr_surface_t *s, unsigned size) {
    return s && s->vram && s->width == size && s->height == size && s->byte_size == size * size &&
           s->format == PVR_TXR_SURFACE_PAL8BPP && s->layout == PVR_TXR_SURFACE_TWIDDLED && !s->mipmapped;
}

static void sprite_material(pvr_sprite_cxt_t *out, const pvr_txr_surface_t *s, bool wave) {
    const uint32_t format = pvr_txr_surface_pvr_format(s) | PVR_TXRFMT_8BPP_PAL(DOTR_DUEL_FX_PALETTE_BANK);
    pvr_sprite_cxt_txr(out, PVR_LIST_TR_POLY, format, s->width, s->height, s->vram,
                       wave ? PVR_FILTER_NONE : PVR_FILTER_BILINEAR);
    out->gen.culling = PVR_CULLING_NONE;
    out->gen.fog_type = PVR_FOG_DISABLE;
    out->depth.comparison = wave ? PVR_DEPTHCMP_GEQUAL : PVR_DEPTHCMP_ALWAYS;
    out->depth.write = PVR_DEPTHWRITE_DISABLE;
    out->blend.src = PVR_BLEND_SRCALPHA;
    out->blend.dst = wave ? PVR_BLEND_ONE : PVR_BLEND_INVSRCALPHA;
    out->txr.env = PVR_TXRENV_MODULATEALPHA;
    out->txr.uv_clamp = PVR_UVCLAMP_UV;
}

int dotr_practice_c612_bind(dotr_practice_c612_materials_t *out,
                             const pvr_txr_surface_t *wave, const pvr_txr_surface_t *flames) {
    if(!out)
        return -EINVAL;
    if(!expected_atlas(wave, DOTR_DUEL_SPARK_SIZE) || !expected_atlas(flames, DOTR_DUEL_HIT_SIZE) ||
       pvr_txr_surface_pvr_format(wave) == UINT32_MAX || pvr_txr_surface_pvr_format(flames) == UINT32_MAX)
        return -EBADMSG;
    pvr_sprite_cxt_t c;
    sprite_material(&c, wave, true);
    for(unsigned i = 0; i < DOTR_C612_WAVE_GAINS; ++i) {
        const unsigned gain = (i + 1) * 16;
        pvr_sprite_compile(&out->wave[i], &c);
        out->wave[i].argb = ((gain * 255 + 64) >> 7) << 24 | 0xffffffu;
    }
    sprite_material(&c, flames, false);
    pvr_sprite_compile(&out->flame[0], &c);
    out->flame[0].argb = 0x408040bfu; /* Original GS 0x20 / 0x40,0x20,0x60. */
    pvr_sprite_compile(&out->flame[1], &c);
    out->flame[1].argb = 0x40ff80ffu; /* Original GS 0x20 / 0x80,0x40,0x80. */
    return 0;
}

int dotr_practice_c612_begin(dotr_practice_c612_t *out, const dotr_practice_c612_materials_t *materials,
                              dotr_field_packet_buffer_t *span, float origin_x, float origin_y) {
    if(!out || !materials || !span || !span->packets || span->bytes > span->capacity ||
       (((uintptr_t)span->packets | span->bytes) & 31u) || !isfinite(origin_x) || !isfinite(origin_y))
        return -EINVAL;
    if(active)
        return -EBUSY;
    out->materials = materials;
    out->span = span;
    out->start = out->next = span->bytes;
    out->x = origin_x;
    out->y = origin_y;
    out->waves = out->flames = out->wave_groups = out->previous_gain = 0;
    out->error = 0;
    active = out;
    return 0;
}

static bool area(const dotr_c612_sprite_t *draw, unsigned a, unsigned b, unsigned c) {
    const int x = (int)draw->x[b] - draw->x[a], y = (int)draw->y[b] - draw->y[a];
    const int s = (int)draw->x[c] - draw->x[a], t = (int)draw->y[c] - draw->y[a];
    return (int64_t)x * t != (int64_t)y * s;
}

static void pack_sprite(pvr_sprite_txr_t *out, const dotr_practice_c612_t *capture,
                        const dotr_c612_sprite_t *draw, bool wave, bool rotate) {
    const float u = wave ? 0.5f / 32 : (1 + 34 * (draw->cell % 3)) / 128.0f;
    const float v = wave ? 0.5f / 32 : (1 + 34 * (draw->cell / 3)) / 128.0f;
    const float edge = wave ? 31.0f / 32 : 31.0f / 128;
    const float near = 0xffffff * 0x1p-24f;
    /* Preserve the TR/BL diagonal. If the first triangle collapsed in
     * the source's 12.4 screen coordinates, let the other plane set up ABC. */
    const unsigned a = rotate ? 1 : 2, b = rotate ? 3 : 0;
    const unsigned c = rotate ? 2 : 1, d = rotate ? 0 : 3;
    const unsigned u_mask = wave ? 2 : 1, v_mask = wave ? 1 : 2;
    *out = (pvr_sprite_txr_t){
        .flags = PVR_CMD_VERTEX_EOL,
        .ax = draw->x[a] * 0x1p-4f - capture->x, .ay = draw->y[a] * 0x1p-4f - capture->y,
        .az = wave ? 1.0f / draw->w[a] : near,
        .auv = PVR_PACK_16BIT_UV(u + (a & u_mask ? edge : 0), v + (a & v_mask ? edge : 0)),
        .bx = draw->x[b] * 0x1p-4f - capture->x, .by = draw->y[b] * 0x1p-4f - capture->y,
        .bz = wave ? 1.0f / draw->w[b] : near,
        .buv = PVR_PACK_16BIT_UV(u + (b & u_mask ? edge : 0), v + (b & v_mask ? edge : 0)),
        .cx = draw->x[c] * 0x1p-4f - capture->x, .cy = draw->y[c] * 0x1p-4f - capture->y,
        .cz = wave ? 1.0f / draw->w[c] : near,
        .cuv = PVR_PACK_16BIT_UV(u + (c & u_mask ? edge : 0), v + (c & v_mask ? edge : 0)),
        .dx = draw->x[d] * 0x1p-4f - capture->x, .dy = draw->y[d] * 0x1p-4f - capture->y,
    };
}

void dotr_practice_c612_sprite(enum dotr_c612_kind kind, const dotr_c612_sprite_t *draw) {
    dotr_practice_c612_t *out = active;
    if(!out || out->error)
        return;
    if(!draw || (unsigned)kind >= DOTR_C612_KINDS || !draw->gain || draw->gain > 128 || (draw->gain & 15)) {
        out->error = -ENOTSUP;
        return;
    }
    const bool rotate = !area(draw, 0, 1, 2);
    if(rotate && !area(draw, 1, 3, 2))
        return;
    if(kind != DOTR_C612_WAVE) {
        if(draw->cell >= 8 || draw->gain != 32 || draw->order || out->flames == DOTR_C612_FLAMES) {
            out->error = -ENOTSUP;
            return;
        }
        out->flame_kinds[out->flames] = kind - DOTR_C612_FLAME_DARK;
        pack_sprite(&out->flame_packets[out->flames++], out, draw, false, rotate);
        return;
    }

    /* Source wave addition is commutative and reads the same scene
     * depth for every particle. Key-zero alpha flames are replayed last.
     * A zero-key wave would share that last bucket and is refused. */
    if(!draw->order || out->flames) {
        out->error = -ENOTSUP;
        return;
    }
    for(unsigned i = 0; i < 4; ++i) {
        if(!(draw->w[i] >= FLT_MIN) || !isfinite(draw->w[i])) {
            out->error = -EBADMSG;
            return;
        }
    }
    const bool header = draw->gain != out->previous_gain;
    const size_t bytes = sizeof(pvr_sprite_txr_t) + header * sizeof(pvr_sprite_hdr_t);
    if(out->waves == DOTR_C612_WAVES || out->wave_groups + header > 4 ||
       bytes > out->span->capacity - out->next) {
        out->error = -ENOSPC;
        return;
    }
    uint8_t *next = (uint8_t *)out->span->packets + out->next;
    if(header) {
        memcpy(next, &out->materials->wave[draw->gain / 16 - 1], sizeof(pvr_sprite_hdr_t));
        next += sizeof(pvr_sprite_hdr_t);
        out->previous_gain = draw->gain;
        ++out->wave_groups;
    }
    pack_sprite((void *)next, out, draw, true, rotate);
    out->next += bytes;
    ++out->waves;
}

int dotr_practice_c612_finish(dotr_practice_c612_t *out, int invocation) {
    if(!out || out != active)
        return -ESTALE;
    active = NULL;
    if(invocation < 0 || out->error)
        return invocation < 0 ? invocation : out->error;
    if(out->span->bytes != out->start)
        return -ESTALE;
    size_t bytes = out->flames * sizeof(pvr_sprite_txr_t);
    for(unsigned i = out->flames; i; --i)
        if(i == out->flames || out->flame_kinds[i] != out->flame_kinds[i - 1])
            bytes += sizeof(pvr_sprite_hdr_t);
    if(bytes > out->span->capacity - out->next)
        return -ENOSPC;
    uint8_t *next = (uint8_t *)out->span->packets + out->next;
    unsigned previous = DOTR_C612_KINDS;
    for(unsigned i = out->flames; i; --i) {
        const unsigned kind = out->flame_kinds[i - 1];
        if(kind != previous) {
            memcpy(next, &out->materials->flame[kind], sizeof(pvr_sprite_hdr_t));
            next += sizeof(pvr_sprite_hdr_t);
            previous = kind;
        }
        memcpy(next, &out->flame_packets[i - 1], sizeof(pvr_sprite_txr_t));
        next += sizeof(pvr_sprite_txr_t);
    }
    out->span->bytes = out->next + bytes;
    return 0;
}
