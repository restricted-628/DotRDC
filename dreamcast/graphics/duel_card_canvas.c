#include "duel_card_canvas.h"

#include <errno.h>
#include <string.h>

#include "duel_card_layout.inc"
#include "hand_crops.inc"

enum { WIDTH = 120, HEIGHT = 180, ART_SIZE = 96, GALLERY_SIZE = 128 };

static unsigned spread(unsigned n) {
    n = (n | (n << 4)) & 0x0f0f;
    n = (n | (n << 2)) & 0x3333;
    return (n | (n << 1)) & 0x5555;
}

static unsigned at(unsigned x, unsigned y) {
    return ((y & 128) << 7) | (spread(x) << 1) | spread(y & 127);
}

static void picture(uint16_t *canvas, const uint8_t *vq) {
    _Static_assert(ART_X == 12 && ART_Y == 19, "hand crop origin");
    for(unsigned y = 0; y < ART_SIZE; ++y) {
        const unsigned py = (2*y + 1) * GALLERY_SIZE / (2*ART_SIZE);
        const uint8_t *indices = vq + 2048 + spread(py);
        uint16_t *row = canvas + spread(ART_Y + y);
        for(unsigned x = 0; x < ART_SIZE; ++x) {
            const unsigned n = indices[hand_columns[x][0]] * 8;
            const uint16_t color = vq[n] | (uint16_t)vq[n + 1] << 8;
            row[hand_columns[x][1]] = color | 0x8000;
        }
    }
}

static void stars(uint16_t *canvas, unsigned level) {
    for(unsigned i = 0; i < level; ++i) {
        const unsigned left = STAR_X + (11 - i) * 8;
        for(unsigned y = 0; y < 8; ++y) {
            for(unsigned x = 0; x < 8; ++x) {
                const uint16_t source = star_argb[y*8 + x];
                if(source & 0x8000)
                    canvas[at(left+x, STAR_Y+y)] = source;
            }
        }
    }
}

static void text_tile(uint16_t *canvas, unsigned glyph, unsigned left, unsigned top) {
    const uint8_t *indices = stat_tiles[glyph];
    for(unsigned y = 0; y < 22; ++y) {
        for(unsigned x = 0; x < 22; ++x) {
            const unsigned index = indices[y*11 + x/2] >> ((x & 1) * 4) & 15;
            const unsigned remain = 128u - text_alpha[index];
            if(remain == 128)
                continue;
            uint16_t *pixel = &canvas[at(left+x, top+y)];
            const unsigned r = ((*pixel >> 10) & 31) * remain >> 7;
            const unsigned g = ((*pixel >> 5) & 31) * remain >> 7;
            const unsigned b = (*pixel & 31) * remain >> 7;
            *pixel = (*pixel & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

static void stat_number(uint16_t *canvas, unsigned value, unsigned x, unsigned y) {
    unsigned column = 4;
    do {
        text_tile(canvas, value % 10, x + 20*column, y);
        value /= 10;
        --column;
    } while(value);
}

static unsigned tint_channel(unsigned dst, unsigned src, unsigned alpha, unsigned mode) {
    const int d = dst << 3;
    int value;
    switch(mode) {
        case 1: value = d + (int)(src * alpha >> 7); break;
        case 2: value = d - (int)(src * alpha >> 7); break;
        default: {
            const int difference = (int)src - d;
            value = difference > 0 ? (difference * (int)alpha) >> 7 : 0;
            break;
        }
    }
    return value <= 0 ? 0 : value >= 255 ? 31 : (unsigned)value >> 3;
}

static void tint_canvas(uint16_t *canvas, const dotr_duel_card_material_t *material) {
    const unsigned mode = material->tint_mode;
    const uint8_t *color = material->tint;
    for(unsigned y = 0; y < HEIGHT; ++y) {
        for(unsigned x = 0; x < WIDTH; ++x) {
            uint16_t *p = &canvas[at(x, y)];
            const unsigned r = tint_channel((*p >> 10) & 31, color[0], color[3], mode);
            const unsigned g = tint_channel((*p >> 5) & 31, color[1], color[3], mode);
            const unsigned b = tint_channel(*p & 31, color[2], color[3], mode);
            *p = (*p & 0x8000) | r << 10 | g << 5 | b;
        }
    }
}

static void extend_clamp(uint16_t *canvas) {
    for(unsigned y = 0; y < HEIGHT; ++y)
        canvas[at(WIDTH, y)] = canvas[at(WIDTH-1, y)];
    for(unsigned x = 0; x <= WIDTH; ++x)
        canvas[at(x, HEIGHT)] = canvas[at(x, HEIGHT-1)];
}

int dotr_duel_small_card_canvas(uint16_t *canvas, size_t words,
                                 const dotr_duel_card_material_t *material,
                                 const dotr_duel_card_skin_view_t *skin,
                                 const dotr_duel_card_art_view_t *art) {
    if(!canvas || !material || !skin || !skin->pixels || !skin->palette ||
       words != DOTR_SMALL_CARD_WORDS || material->large || material->level > 12 ||
       material->attack > 9999 || material->defense > 9999 || material->tint_mode > 3 ||
       material->face > DOTR_CARD_FACE || material->skin >= 10 ||
       material->face != skin->face || material->skin != skin->skin)
        return -EINVAL;
    if(material->face == DOTR_CARD_FACE) {
        if(!art || !art->payload)
            return -EAGAIN;
        if(art->bytes != DOTR_CARD_ART_BYTES || art->row >= 871 ||
           (art->row != material->picture && art->row != material->alternate_picture))
            return -EINVAL;
    }
    if(skin->cropped) {
        if(material->face != DOTR_CARD_FACE || skin->pixels != (const uint8_t *)canvas)
            return -EINVAL;
        /* The source is a dense prefix of the destination's Morton spans.
         * Walking backwards keeps every unread index below the next write. */
        unsigned src = 7 * 2048, end = DOTR_SMALL_CARD_WORDS;
        for(unsigned i = 0; i < sizeof(hand_spans)/sizeof(*hand_spans); ++i) {
            unsigned top = hand_spans[i][1];
            memset(canvas + top, 0, (end - top) * sizeof(*canvas));
            end = hand_spans[i][0];
            while(top > end)
                canvas[--top] = skin->palette[skin->pixels[--src]];
        }
    } else if(skin->pixels == (const uint8_t *)canvas) {
        /* Each two-byte write can only overlap index bytes already consumed. */
        for(size_t n = words; n-- > 0;)
            canvas[n] = skin->palette[skin->pixels[n]];
    } else {
        memset(canvas, 0, words * sizeof(*canvas));
        for(unsigned y = 0; y < HEIGHT; ++y) {
            for(unsigned x = 0; x < WIDTH; ++x) {
                const unsigned n = at(x, y);
                canvas[n] = skin->palette[skin->pixels[n]];
            }
        }
    }
    if(material->face == DOTR_CARD_FACE) {
        stars(canvas, material->level);
        picture(canvas, art->payload);
        if(material->show_stats) {
            text_tile(canvas, 10, ATK_LABEL_X, ATK_LABEL_Y);
            stat_number(canvas, material->attack, ATK_X, ATK_Y);
            text_tile(canvas, 11, DEF_LABEL_X, DEF_LABEL_Y);
            stat_number(canvas, material->defense, DEF_X, DEF_Y);
        }
    }
    if(material->tint_mode && material->tint[3])
        tint_canvas(canvas, material);
    extend_clamp(canvas);
    return 0;
}

/* The two canvas sizes share the same twelve 22x22 glyphs. */
const uint8_t *dotr_clash_stat_tiles(void) {
    return (const uint8_t *)stat_tiles;
}
