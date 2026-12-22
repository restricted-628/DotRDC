#ifndef DOTR_MODEL_SPAN_DC_H
#define DOTR_MODEL_SPAN_DC_H

#include <stdint.h>
#include "render/rh2_span.h"

/* Validate before the first in-place relocation. All offsets are relative
 * to this member, never the enclosing merge or the allocation capacity. */
static int model_range(u32 offset, u32 size, u32 limit) {
    return !(offset & 3) && offset <= limit && size <= limit - offset;
}

/* The NAB files used here have a plain channel table, not the variant
 * which relocates extra words immediately before every key array. */
static u32 model_motion_span(const u32 *m, u32 left) {
    if (!m || ((uintptr_t)m & 3) || left < 28 || m[0] != 0x1a544f4d) return 0;
    u32 bytes = m[1], nodes = m[4], data = m[5];
    if (bytes > left || (bytes & 3) || !nodes || nodes > 65535 ||
        data < 28 || !model_range(data, 12, bytes) || m[6] >= bytes) return 0;
    const u32 *motion = m + data / 4;
    u32 channels = motion[2] & 63, table = motion[0];
    if ((channels != 3 && channels != 7) || motion[1] < 2) return 0;
    channels = channels == 3 ? 2 : 3;
    u32 span = nodes * channels * 8;
    if (table < data + 12 || !model_range(table, span, bytes)) return 0;
    const u32 *row = m + table / 4;
    for (u32 i = 0; i < nodes; ++i, row += 2 * channels) {
        for (u32 j = 0; j < channels; ++j) {
            u32 at = row[j], count = row[j + channels];
            if (at && (at < table + span || (at & 3) || at > bytes ||
                       !count || count > (bytes - at) / 16)) return 0;
        }
    }
    return bytes;
}

/* RhModel_BindAddress uses a sentinel, not the relocation table length.
 * Its write targets must not alias the table, directory or RH2 records. */
static int model_relocations(const u32 *h) {
    const u32 *list = h + h[20] / 4;
    for (u32 i = 0; i < h[21] / 4; ++i) {
        if (list[i] == 0xffffffffu) return 1;
        u32 kind = list[i] >> 28, at = list[i] & 0xfffffff;
        if (kind < 2 || kind > 5) return 0;
        u32 section = 2 * kind + 2;
        if (!model_range(at, 4, h[section + 1])) return 0;
        u32 value = h[(h[section] + at) / 4];
        kind = value >> 28;
        if (kind < 2 || kind > 5 || (value & 0xfffffff) >= h[2 * kind + 3]) return 0;
    }
    return 0;
}

static int model_body_span(const u32 *h, u32 bytes, int packed) {
    if (!h || ((uintptr_t)h & 3) || bytes < 112 || h[0] != 0x304852 ||
        h[2] > bytes || h[5] < 64) return 0;
    u32 end = 112;
    for (unsigned i = 4; i <= 22; i += 2) {
        if (!h[i+1]) continue;
        if (h[i] < end || !model_range(h[i], h[i+1], h[2])) return 0;
        end = h[i] + h[i+1];
    }
    if (h[21] < 4 || !model_relocations(h)) return 0;
    if (packed && (h[3] < h[2] || !model_range(h[3], 0, bytes))) return 0;
    if (!h[15]) return 1;
    const u32 *dir = h + h[14] / 4;
    if (h[15] < 16 || dir[0] > (h[15] - 16) / 16) return 0;
    if (!packed) return 1; /* loose rows contain names, not offsets */
    end = h[2];
    for (u32 i = 0; i < dir[0]; ++i) {
        const u32 *row = dir + 4 + 4 * i;
        if (!row[0]) {
            if (row[2]) return 0;
            continue;
        }
        if (row[0] < end || !model_range(row[0], 0, h[3])) return 0;
        u32 size = rh2_size(h + row[0] / 4, h[3] - row[0]);
        if (!size) return 0;
        end = row[0] + size;
        if (row[2]) {
            if (row[2] < end) return 0;
            end = row[2];
            do {
                if (!model_range(end, 24, h[3])) return 0;
                end += 24;
            } while (!(h[end / 4 - 6] & 1));
        }
    }
    return 1;
}

static int model_pack_span(const u32 *h, u32 bytes) {
    if (!model_body_span(h, bytes, 1)) return 0;
    u32 at = h[3];
    for (unsigned bit = 0; bit <= 21; ++bit) {
        if (!(h[1] & (1u << bit))) continue;
        const u32 *p = h + at / 4;
        u32 left = bytes - at, size;
        if (bit < 8) size = model_motion_span(p, left);
        else if (bit == 8 || bit == 10) size = 0x8000;
        else if (bit <= 18) size = rh2_size(p, left);
        else if (bit <= 20) {
            if (left < 16 || p[2] < 16 || p[2] > left || !p[3]) return 0;
            size = (p[2] + 15) & ~15u;
        } else return left >= 4; /* final opaque payload; no relocation */
        if (!size || size > left) return 0;
        at += size;
    }
    return 1;
}

#endif
