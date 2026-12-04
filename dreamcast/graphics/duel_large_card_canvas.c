#include "duel_large_card_canvas.h"

#include <errno.h>

#include "duel_large_card_layout.inc"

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

static unsigned at(unsigned x, unsigned y) {
    return ((y & 256) << 8) | (spread(x) << 1) | spread(y & 255);
}

int dotr_duel_large_card_skin(uint16_t *canvas, size_t words, unsigned first_row, unsigned row_count,
                             const uint8_t *indices, size_t bytes, const uint16_t palette[256]) {
    if(!canvas || !indices || !palette || words != DOTR_LARGE_CARD_WORDS ||
       first_row > DOTR_LARGE_CARD_ROWS || row_count > DOTR_LARGE_CARD_ROWS - first_row ||
       bytes != row_count * DOTR_LARGE_CARD_WIDTH)
        return -EINVAL;
    for(unsigned y = first_row; y < first_row + row_count; ++y) {
        const unsigned column = at(0, y);
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
            canvas[column | spread(x) << 1] = palette[*indices++];
    }
    return 0;
}

static void overlay_art(uint16_t *canvas, const uint8_t *picture) {
    for(unsigned y = 0; y < ART_SIDE; ++y) {
        const unsigned source_y = large_picture_offsets[y];
        for(unsigned x = 0; x < ART_SIDE; ++x) {
            const unsigned codeword = picture[2048 + (source_y | (large_picture_offsets[x] << 1))] * 8;
            const unsigned value = picture[codeword] | (uint16_t)picture[codeword + 1] << 8;
            canvas[at(LARGE_PICTURE_X + x, LARGE_PICTURE_Y + y)] = value | 0x8000u;
        }
    }
}

static void badge(uint16_t *canvas, const uint16_t *texels, unsigned left, unsigned top, unsigned side) {
    for(unsigned y = 0; y < side; ++y) {
        for(unsigned x = 0; x < side; ++x) {
            const uint16_t value = *texels++;
            if(value & 0x8000)
                canvas[at(left + x, top + y)] = value;
        }
    }
}

static void mask(uint16_t *canvas, const uint8_t *indices, unsigned left, unsigned top, unsigned width) {
    const unsigned stride = (width + 1) >> 1;
    for(unsigned y = 0; y < GLYPH; ++y) {
        for(unsigned x = 0; x < width; ++x) {
            const unsigned sample = indices[y * stride + x / 2] >> ((x & 1) * 4) & 15;
            const unsigned remain = 128u - large_card_alpha[sample];
            if(remain == 128)
                continue;
            uint16_t *pixel = &canvas[at(left + x, top + y)];
            const unsigned r = ((*pixel >> 10) & 31) * remain >> 7;
            const unsigned g = ((*pixel >> 5) & 31) * remain >> 7;
            const unsigned b = (*pixel & 31) * remain >> 7;
            *pixel = (*pixel & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

static void stat(uint16_t *canvas, const uint8_t *digits, unsigned value, unsigned x, unsigned y) {
    unsigned column = 4;
    do {
        mask(canvas, digits + GLYPH_BYTES * (value % 10), x + GLYPH * column, y, GLYPH);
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

static void tint(uint16_t *canvas, const dotr_duel_card_material_t *material) {
    const uint8_t *color = material->tint;
    for(unsigned y = 0; y < DOTR_LARGE_CARD_ROWS; ++y) {
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x) {
            uint16_t *pixel = &canvas[at(x, y)];
            const unsigned r = tint_channel((*pixel >> 10) & 31, color[0], color[3], material->tint_mode);
            const unsigned g = tint_channel((*pixel >> 5) & 31, color[1], color[3], material->tint_mode);
            const unsigned b = tint_channel(*pixel & 31, color[2], color[3], material->tint_mode);
            *pixel = (*pixel & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

int dotr_duel_large_card_finish(uint16_t *canvas, size_t words, const dotr_duel_card_material_t *material,
                               const dotr_duel_card_art_view_t *art, const dotr_duel_large_card_detail_t *detail) {
    if(!canvas || !material || !material->large || words != DOTR_LARGE_CARD_WORDS ||
       material->face > DOTR_CARD_FACE || material->tint_mode > 3)
        return -EINVAL;
    if(material->face == DOTR_CARD_FACE) {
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
        for(unsigned i = 0; i < material->level; ++i)
            badge(canvas, detail->badge_words, LARGE_STARS_X + 17 * (11 - i), LARGE_STARS_Y, 16);
        overlay_art(canvas, art->payload);
        badge(canvas, detail->badge_words + 16 * 16 + material->attribute * 24 * 24,
              LARGE_ATTRIBUTE_X, LARGE_ATTRIBUTE_Y, 24);
        mask(canvas, detail->name_mask, LARGE_NAME_X, LARGE_NAME_Y, width);
        if(material->show_stats) {
            const uint8_t *digits = detail->digit_masks;
            mask(canvas, digits + 10 * GLYPH_BYTES, LARGE_ATK_LABEL_X, LARGE_ATK_LABEL_Y, GLYPH);
            stat(canvas, digits, material->attack, LARGE_ATTACK_X, LARGE_ATTACK_Y);
            mask(canvas, digits + 11 * GLYPH_BYTES, LARGE_DEF_LABEL_X, LARGE_DEF_LABEL_Y, GLYPH);
            stat(canvas, digits, material->defense, LARGE_DEFENSE_X, LARGE_DEFENSE_Y);
        }
    }
    if(material->tint_mode && material->tint[3])
        tint(canvas, material);
    /* Bilinear reads at the content edge repeat the last authored row. */
    for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
        canvas[at(x, DOTR_LARGE_CARD_ROWS)] = canvas[at(x, DOTR_LARGE_CARD_ROWS - 1)];
    for(unsigned y = DOTR_LARGE_CARD_ROWS + 1; y < DOTR_LARGE_CARD_HEIGHT; ++y) {
        for(unsigned x = 0; x < DOTR_LARGE_CARD_WIDTH; ++x)
            canvas[at(x, y)] = 0;
    }
    return 0;
}
