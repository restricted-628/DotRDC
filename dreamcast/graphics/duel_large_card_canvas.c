#include "duel_large_card_io.h"

#include <errno.h>

#include "duel_large_card_layout.inc"
#include "field_layers.inc"

enum { GLYPH = 22, GLYPH_BYTES = 242, NAME_LIMIT = 192, ART_SIDE = 192 };

_Static_assert(LARGE_PICTURE_X + ART_SIDE <= DOTR_LARGE_CARD_WIDTH &&
               LARGE_PICTURE_Y + ART_SIDE <= DOTR_LARGE_CARD_ROWS &&
               LARGE_NAME_X + NAME_LIMIT <= DOTR_LARGE_CARD_WIDTH &&
               LARGE_DEFENSE_X + GLYPH * 5 <= DOTR_LARGE_CARD_WIDTH &&
               LARGE_DEFENSE_Y + GLYPH <= DOTR_LARGE_CARD_ROWS, "authored full-card layer bounds");

static unsigned spread(unsigned n) {
    n = (n | (n << 4)) & 0x0f0f;
    n = (n | (n << 2)) & 0x3333;
    return (n | (n << 1)) & 0x5555;
}

enum { CARD_CANVAS, CARD_BAND, CARD_FIELD, CARD_CLASH };

typedef struct {
    uint16_t *texels;
    unsigned first, end, layout;
} card_rows_t;

static unsigned sample_step(const card_rows_t *rows) {
    return rows->layout == CARD_FIELD ? 4 : rows->layout == CARD_CLASH ? 2 : 1;
}

/* Point-sample source positions 2, 6, 10 ... across the entire face.
 * Align a layer's first texel to this grid even when its origin is odd. */
static unsigned first_sample(unsigned origin, unsigned step) {
    return (step / 2 - origin) & (step - 1);
}

static uint16_t *pixel(const card_rows_t *rows, unsigned x, unsigned y) {
    unsigned address;
    if(rows->layout == CARD_FIELD) {
        x >>= 2;
        y >>= 2;
        address = ((y & 64) << 6) | (spread(x) << 1) | spread(y & 63);
    } else if(rows->layout == CARD_CLASH) {
        x >>= 1;
        y >>= 1;
        address = ((y & 128) << 7) | (spread(x) << 1) | spread(y & 127);
    } else if(rows->layout == CARD_BAND) {
        address = ((x & 128) << 7) | (spread(x & 127) << 1) | spread(y - rows->first);
    } else {
        address = ((y & 256) << 8) | (spread(x) << 1) | spread(y & 255);
    }
    return rows->texels + address;
}

static void skin_rows(const card_rows_t *rows, unsigned end, const uint8_t *indices, const uint16_t *palette) {
    for(unsigned y = rows->first; y < end; ++y) {
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
            *pixel(rows, x, y) = palette[*indices++];
    }
}

int dotr_duel_large_card_skin(uint16_t *canvas, size_t words, unsigned first_row, unsigned row_count,
                             const uint8_t *indices, size_t bytes, const uint16_t palette[256]) {
    if(!canvas || !indices || !palette || words != DOTR_LARGE_CARD_WORDS ||
       first_row > DOTR_LARGE_CARD_ROWS || row_count > DOTR_LARGE_CARD_ROWS - first_row ||
       bytes != row_count * DOTR_LARGE_CARD_WIDTH)
        return -EINVAL;
    const card_rows_t rows = {canvas, first_row, first_row + row_count, CARD_CANVAS};
    skin_rows(&rows, rows.end, indices, palette);
    return 0;
}

static void overlay_art(const card_rows_t *rows, const uint8_t *picture) {
    const unsigned step = sample_step(rows);
    for(unsigned y = first_sample(LARGE_PICTURE_Y, step); y < ART_SIDE; y += step) {
        const unsigned dst_y = LARGE_PICTURE_Y + y;
        if(dst_y < rows->first || dst_y >= rows->end)
            continue;
        const unsigned source_y = large_picture_offsets[y];
        for(unsigned x = first_sample(LARGE_PICTURE_X, step); x < ART_SIDE; x += step) {
            const unsigned codeword = picture[2048 + (source_y | (large_picture_offsets[x] << 1))] * 8;
            const unsigned value = picture[codeword] | (uint16_t)picture[codeword + 1] << 8;
            *pixel(rows, LARGE_PICTURE_X + x, dst_y) = value | 0x8000u;
        }
    }
}

static void badge(const card_rows_t *rows, const uint16_t *texels, unsigned left, unsigned top, unsigned side) {
    const unsigned step = sample_step(rows);
    for(unsigned y = first_sample(top, step); y < side; y += step) {
        if(top + y < rows->first || top + y >= rows->end)
            continue;
        for(unsigned x = first_sample(left, step); x < side; x += step) {
            const uint16_t value = texels[y * side + x];
            if(value & 0x8000)
                *pixel(rows, left + x, top + y) = value;
        }
    }
}

static void mask(const card_rows_t *rows, const uint8_t *indices, unsigned left, unsigned top, unsigned width) {
    const unsigned stride = (width + 1) >> 1;
    const unsigned step = sample_step(rows);
    for(unsigned y = first_sample(top, step); y < GLYPH; y += step) {
        if(top + y < rows->first || top + y >= rows->end)
            continue;
        for(unsigned x = first_sample(left, step); x < width; x += step) {
            const unsigned sample = indices[y * stride + x / 2] >> ((x & 1) * 4) & 15;
            const unsigned remain = 128u - large_card_alpha[sample];
            if(remain == 128)
                continue;
            uint16_t *word = pixel(rows, left + x, top + y);
            const unsigned r = ((*word >> 10) & 31) * remain >> 7;
            const unsigned g = ((*word >> 5) & 31) * remain >> 7;
            const unsigned b = (*word & 31) * remain >> 7;
            *word = (*word & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

static void stat(const card_rows_t *rows, const uint8_t *digits, unsigned value, unsigned x, unsigned y) {
    unsigned column = 4;
    do {
        mask(rows, digits + GLYPH_BYTES * (value % 10), x + GLYPH * column, y, GLYPH);
        value /= 10;
        --column;
    } while(value);
}

static unsigned tint_channel(unsigned value, unsigned src, unsigned alpha, unsigned mode) {
    const int dst = value << 3;
    int result;
    switch(mode) {
        case 1: result = dst + (int)(src * alpha >> 7); break;
        case 2: result = dst - (int)(src * alpha >> 7); break;
        default: {
            const int difference = (int)src - dst;
            result = difference > 0 ? (difference * (int)alpha) >> 7 : 0;
            break;
        }
    }
    return result <= 0 ? 0 : result >= 255 ? 31 : (unsigned)result >> 3;
}

static void tint(const card_rows_t *rows, const dotr_duel_card_material_t *material) {
    const uint8_t *color = material->tint;
    const unsigned step = sample_step(rows);
    for(unsigned y = rows->first + first_sample(rows->first, step); y < rows->end; y += step) {
        for(unsigned x = step / 2; x < DOTR_LARGE_CARD_WIDTH; x += step) {
            uint16_t *word = pixel(rows, x, y);
            const unsigned r = tint_channel((*word >> 10) & 31, color[0], color[3], material->tint_mode);
            const unsigned g = tint_channel((*word >> 5) & 31, color[1], color[3], material->tint_mode);
            const unsigned b = tint_channel(*word & 31, color[2], color[3], material->tint_mode);
            *word = (*word & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

static int validate_material(const dotr_duel_card_material_t *material,
                             const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail) {
    if(!material || !material->large || material->face > DOTR_CARD_FACE || material->tint_mode > 3)
        return -EINVAL;
    if(material->face != DOTR_CARD_FACE)
        return 0;
    if(!art || !art->payload || !detail || !detail->badge_words || !detail->name_mask ||
       (material->show_stats && !detail->digit_masks))
        return -EAGAIN;
    const unsigned width = detail->name_width;
    if(material->level > 12 || material->attribute >= 9 || material->attack > 9999 ||
       material->defense > 9999 || !width || width > NAME_LIMIT ||
       detail->name_message != material->name || detail->name_bytes != GLYPH * ((width + 1) >> 1) ||
       art->bytes != DOTR_CARD_ART_BYTES || art->row >= 871 ||
       (art->row != material->picture && art->row != material->alternate_picture))
        return -EINVAL;
    return 0;
}

static void finish_rows(const card_rows_t *rows, const dotr_duel_card_material_t *material,
                        const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail,
                        unsigned end) {
    if(rows->first < rows->end && material->face == DOTR_CARD_FACE) {
        for(unsigned i = 0; i < material->level; ++i)
            badge(rows, detail->badge_words, LARGE_STARS_X + 17 * (11 - i), LARGE_STARS_Y, 16);
        overlay_art(rows, art->payload);
        badge(rows, detail->badge_words + 16 * 16 + material->attribute * 24 * 24,
              LARGE_ATTRIBUTE_X, LARGE_ATTRIBUTE_Y, 24);
        mask(rows, detail->name_mask, LARGE_NAME_X, LARGE_NAME_Y, detail->name_width);
        if(material->show_stats) {
            const uint8_t *digits = detail->digit_masks;
            mask(rows, digits + 10 * GLYPH_BYTES, LARGE_ATK_LABEL_X, LARGE_ATK_LABEL_Y, GLYPH);
            stat(rows, digits, material->attack, LARGE_ATTACK_X, LARGE_ATTACK_Y);
            mask(rows, digits + 11 * GLYPH_BYTES, LARGE_DEF_LABEL_X, LARGE_DEF_LABEL_Y, GLYPH);
            stat(rows, digits, material->defense, LARGE_DEFENSE_X, LARGE_DEFENSE_Y);
        }
    }
    if(material->tint_mode && material->tint[3])
        tint(rows, material);

    /* Bilinear reads at the content edge repeat the last sampled row. */
    if(rows->layout == CARD_FIELD) {
        for(unsigned x = 2; x < DOTR_LARGE_CARD_WIDTH; x += 4)
            *pixel(rows, x, DOTR_LARGE_CARD_ROWS + 2) = *pixel(rows, x, DOTR_LARGE_CARD_ROWS - 2);
        return;
    }
    unsigned y = rows->end;
    if(y == DOTR_LARGE_CARD_ROWS && rows->first < y) {
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
            *pixel(rows, x, y) = *pixel(rows, x, y - 1);
        ++y;
    }
    for(; y < end; ++y) {
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
            *pixel(rows, x, y) = 0;
    }
}

int dotr_duel_large_card_finish(uint16_t *canvas, size_t words, const dotr_duel_card_material_t *material,
                               const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail) {
    if(!canvas || words != DOTR_LARGE_CARD_WORDS)
        return -EINVAL;
    const int status = validate_material(material, art, detail);
    if(status < 0)
        return status;
    const card_rows_t rows = {canvas, 0, DOTR_LARGE_CARD_ROWS, CARD_CANVAS};
    finish_rows(&rows, material, art, detail, DOTR_LARGE_CARD_HEIGHT);
    return 0;
}

int dotr_duel_field_card_finish(uint16_t *canvas, size_t words, const dotr_duel_card_material_t *material,
                               const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail) {
    if(!canvas || words != DOTR_FIELD_CARD_WORDS)
        return -EINVAL;
    const int status = validate_material(material, art, detail);
    if(status < 0)
        return status;
    const card_rows_t rows = {canvas, 0, DOTR_LARGE_CARD_ROWS, CARD_FIELD};
    finish_rows(&rows, material, art, detail, DOTR_LARGE_CARD_ROWS);
    return 0;
}

int dotr_duel_large_card_band(uint16_t *tiles, size_t words, unsigned band, const uint8_t *indices,
                              size_t bytes, const uint16_t palette[256],
                              const dotr_duel_card_material_t *material, const dotr_duel_card_art_view_t *art,
                              const dotr_duel_large_card_detail_t *detail, size_t offsets[2]) {
    if(!tiles || words != DOTR_LARGE_CARD_BAND_WORDS || band >= DOTR_LARGE_CARD_BANDS || !offsets)
        return -EINVAL;

    const unsigned first = band * DOTR_LARGE_CARD_BAND_ROWS;
    const unsigned limit = first + DOTR_LARGE_CARD_BAND_ROWS;
    const unsigned end = limit < DOTR_LARGE_CARD_ROWS ? limit :
                         first < DOTR_LARGE_CARD_ROWS ? DOTR_LARGE_CARD_ROWS : first;
    if(bytes != (end - first) * DOTR_LARGE_CARD_WIDTH || (bytes && (!indices || !palette)))
        return -EINVAL;
    const int status = validate_material(material, art, detail);
    if(status < 0)
        return status;

    const card_rows_t rows = {tiles, first, end, CARD_BAND};
    skin_rows(&rows, end, indices, palette);
    finish_rows(&rows, material, art, detail, limit);
    offsets[0] = ((band / 2) * 256 * 256 + (band % 2) * 128 * 128) * sizeof(*tiles);
    offsets[1] = offsets[0] + 2 * DOTR_LARGE_CARD_TILE_BYTES;
    return 0;
}

/* Both frame sizes use pre-sampled badges. */
static void field_stamp(const card_rows_t *rows, unsigned left, unsigned top, unsigned side,
                        const uint16_t *texels) {
    const unsigned step = sample_step(rows);
    for(unsigned y = first_sample(top, step); y < side; y += step)
        for(unsigned x = first_sample(left, step); x < side; x += step) {
            const uint16_t color = *texels++;
            if(color & 0x8000)
                *pixel(rows, left+x, top+y) = color;
        }
}

static void field_ink(const card_rows_t *rows, unsigned left, unsigned top, unsigned width,
                      const uint8_t *mask) {
    const unsigned step = sample_step(rows);
    for(unsigned y = first_sample(top, step); y < GLYPH; y += step)
        for(unsigned x = first_sample(left, step); x < width; x += step) {
            unsigned sample = *mask++;
            const unsigned remain = 128u - (step == 2 ? sample : large_card_alpha[sample]);
            if(remain == 128)
                continue;
            uint16_t *word = pixel(rows, left+x, top+y);
            const unsigned r = ((*word >> 10) & 31) * remain >> 7;
            const unsigned g = ((*word >> 5) & 31) * remain >> 7;
            const unsigned b = (*word & 31) * remain >> 7;
            *word = (*word & 0x8000) | r << 10 | g << 5 | b;
        }
}

static void field_number(const card_rows_t *rows, unsigned value, unsigned x, unsigned y) {
    unsigned column = 4;
    do {
        const unsigned left = x + GLYPH * column--;
        const unsigned bank = first_sample(left, 4) == 1 ? 0 : 10;
        field_ink(rows, left, y, GLYPH, field_masks[bank + value%10]);
        value /= 10;
    } while(value);
}

int dotr_duel_field_layers(uint16_t *canvas, const dotr_duel_card_material_t *m,
                           const dotr_field_face_t *face, const dotr_duel_card_art_view_t *override) {
    if(!canvas || !m || !m->large || m->face > DOTR_CARD_FACE || m->tint_mode > 3)
        return -EINVAL;
    const card_rows_t rows = {canvas, 0, DOTR_LARGE_CARD_ROWS, CARD_FIELD};
    if(m->face == DOTR_CARD_FACE) {
        if(!face || m->level > 12 || m->attribute >= 9 || m->attack > 9999 || m->defense > 9999)
            return -EINVAL;
        if(override && (!override->payload || override->bytes != DOTR_CARD_ART_BYTES ||
           override->row >= 871 || (override->row != m->picture && override->row != m->alternate_picture)))
            return -EINVAL;
        for(unsigned i = 0; i < m->level; ++i) {
            const unsigned left = LARGE_STARS_X + 17 * (11-i);
            field_stamp(&rows, left, LARGE_STARS_Y, 16, field_stars[first_sample(left, 4)]);
        }
        if(override) {
            overlay_art(&rows, override->payload);
        } else {
            const uint8_t *src = face->indices;
            for(unsigned y = 0; y < 48; ++y) {
                const unsigned row = LARGE_PICTURE_Y/4 + y;
                uint16_t *dst = canvas + ((row & 64) << 6) + spread(row & 63);
                for(unsigned x = 0; x < 48; ++x)
                    dst[field_columns[x]] = face->palette[*src++];
            }
        }
        field_stamp(&rows, LARGE_ATTRIBUTE_X, LARGE_ATTRIBUTE_Y, 24, field_attrs[m->attribute]);
        field_ink(&rows, LARGE_NAME_X, LARGE_NAME_Y, NAME_LIMIT, face->name);
        if(m->show_stats) {
            field_ink(&rows, LARGE_ATK_LABEL_X, LARGE_ATK_LABEL_Y, GLYPH, field_masks[20]);
            field_number(&rows, m->attack, LARGE_ATTACK_X, LARGE_ATTACK_Y);
            field_ink(&rows, LARGE_DEF_LABEL_X, LARGE_DEF_LABEL_Y, GLYPH, field_masks[21]);
            field_number(&rows, m->defense, LARGE_DEFENSE_X, LARGE_DEFENSE_Y);
        }
    }
    if(m->tint_mode && m->tint[3])
        tint(&rows, m);
    for(unsigned x = 2; x < DOTR_LARGE_CARD_WIDTH; x += 4)
        *pixel(&rows, x, DOTR_LARGE_CARD_ROWS + 2) = *pixel(&rows, x, DOTR_LARGE_CARD_ROWS - 2);
    return 0;
}

extern const uint8_t *dotr_clash_stat_tiles(void);

/* A 4x4 block of gallery indices is contiguous in Morton order. Filter
 * it to 3x3 instead of dropping seven of its sixteen samples. Ten-bit
 * lanes keep the channel sums separate through both passes (max 496). */
static inline uint16_t average_color(uint32_t channels) {
    channels += 8u | (8u << 10) | (8u << 20);
    return 0x8000u | ((channels >> 4) & 31) | ((channels >> 9) & 992) |
           ((channels >> 14) & 0x7c00);
}

static void clash_picture(const card_rows_t *rows, const uint8_t *picture) {
    /* The final Morton block has no live pixels. Badges and name have already
     * been consumed, so the slot itself can hold the expanded palette. */
    uint32_t *palette = (void *)(rows->texels + DOTR_SMALL_CARD_WORDS - 4096);
    for(unsigned i = 0; i < 256; ++i) {
        uint16_t c = picture[i*8] | (uint16_t)picture[i*8+1] << 8;
        palette[i] = (c & 31) | ((c & 992u) << 5) | ((c & 0x7c00u) << 10);
    }
    for(unsigned y = 0; y < 32; ++y) {
        unsigned dy[3];
        for(unsigned i = 0; i < 3; ++i) {
            unsigned v = LARGE_PICTURE_Y/2 + 3*y+i;
            dy[i] = ((v & 128) << 7) | spread(v & 127);
        }
        for(unsigned x = 0; x < 32; ++x) {
            const uint8_t *src = picture + 2048 + ((2*spread(x) + spread(y)) << 4);
            uint32_t line[4][3];
            for(unsigned i = 0; i < 4; ++i) {
                const uint8_t *p = src + (i & 1) + 2*(i & 2);
                uint32_t a = palette[p[0]], b = palette[p[2]], c = palette[p[8]], d = palette[p[10]];
                line[i][0] = a*3+b;
                line[i][1] = (b+c)*2;
                line[i][2] = c+d*3;
            }
            for(unsigned j = 0; j < 3; ++j) {
                uint16_t *dst = rows->texels + 2*spread(LARGE_PICTURE_X/2 + 3*x+j);
                dst[dy[0]] = average_color(3*line[0][j]+line[1][j]);
                dst[dy[1]] = average_color(2*(line[1][j]+line[2][j]));
                dst[dy[2]] = average_color(line[2][j]+3*line[3][j]);
            }
        }
    }
}

int dotr_clash_canvas(uint16_t *canvas, const dotr_duel_card_material_t *m,
                      const dotr_duel_card_art_view_t *art) {
    if(!canvas || !m || !m->large || m->face != DOTR_CARD_FACE || m->level > 12 || m->attribute >= 9 ||
       m->attack > 9999 || m->defense > 9999 || m->tint_mode > 3 || !art || !art->payload ||
       art->bytes != DOTR_CARD_ART_BYTES || art->row >= 871 ||
       (art->row != m->picture && art->row != m->alternate_picture))
        return -EINVAL;
    /* The cooker proves the forward writes cannot reach unread indices.
     * The highest visible Morton address is below the final 64x64 tile. */
    enum { FRAME_INDICES = 14720, STAR_WORDS = 2*8*8, ATTR_WORDS = 9*12*12 };
    _Static_assert(FRAME_INDICES + 2*(256 + STAR_WORDS + ATTR_WORDS) <= DOTR_CLASH_FRAME,
                   "clash frame storage");
    _Static_assert(DOTR_CLASH_OFFSET + FRAME_INDICES >= (DOTR_SMALL_CARD_WORDS-4096)*2,
                   "clash palette outside visible rows");
    const uint8_t *frame = (const uint8_t *)canvas + DOTR_CLASH_OFFSET;
    const uint16_t *palette = (const void *)(frame + FRAME_INDICES);
    const uint16_t *stars = palette + 256, *attrs = stars + STAR_WORDS;
    const uint8_t *src = frame;
    for(unsigned i = 0; i < sizeof(clash_spans)/sizeof(*clash_spans); ++i)
        for(unsigned j = clash_spans[i][0]; j < clash_spans[i][1]; ++j)
            canvas[j] = palette[*src++];
    const card_rows_t rows = {canvas, 0, DOTR_LARGE_CARD_ROWS, CARD_CLASH};
    for(unsigned i = 0; i < m->level; ++i) {
        unsigned left = LARGE_STARS_X + 17*(11-i);
        field_stamp(&rows, left, LARGE_STARS_Y, 16, stars + 64*first_sample(left, 2));
    }
    field_stamp(&rows, LARGE_ATTRIBUTE_X, LARGE_ATTRIBUTE_Y, 24, attrs + 144*m->attribute);
    field_ink(&rows, LARGE_NAME_X, LARGE_NAME_Y, NAME_LIMIT, frame + DOTR_CLASH_FRAME);
    clash_picture(&rows, art->payload);
    if(m->show_stats) {
        const uint8_t *digits = dotr_clash_stat_tiles();
        mask(&rows, digits + 10 * GLYPH_BYTES, LARGE_ATK_LABEL_X, LARGE_ATK_LABEL_Y, GLYPH);
        stat(&rows, digits, m->attack, LARGE_ATTACK_X, LARGE_ATTACK_Y);
        mask(&rows, digits + 11 * GLYPH_BYTES, LARGE_DEF_LABEL_X, LARGE_DEF_LABEL_Y, GLYPH);
        stat(&rows, digits, m->defense, LARGE_DEFENSE_X, LARGE_DEFENSE_Y);
    }
    if(m->tint_mode && m->tint[3])
        tint(&rows, m);
    for(unsigned x = 1; x < DOTR_LARGE_CARD_WIDTH; x += 2)
        *pixel(&rows, x, DOTR_LARGE_CARD_ROWS+1) = *pixel(&rows, x, DOTR_LARGE_CARD_ROWS-1);
    return 0;
}
