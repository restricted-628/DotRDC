/* Host oracle: compare the former large-face sampling and the direct
 * field samples with real asset rows and changing live overlays. */
#include "duel_large_card_canvas.h"
#include "model_range.h"
#include "duel_large_card_ranges.inc"
#include "duel_field_card_ranges.inc"
#include "duel_card_skin_ranges.inc"
#include "hand_skin.inc"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char details[DUEL_LARGE_CARD_FILE_BYTES], skins[DUEL_FIELD_FILE_BYTES];
static unsigned char pictures[871 * DOTR_CARD_ART_BYTES];
static dotr_field_face_t records[854];
static uint8_t full[DUEL_CARD_SKIN_FILE_BYTES], compact[HAND_SKIN_BYTES];

static unsigned spread(unsigned x) {
    unsigned n = 0;
    for(unsigned i=0; i<7; ++i) n |= ((x>>i)&1u) << (2*i);
    return n;
}

static void hand(void) {
    uint16_t palette[256], a[DOTR_SMALL_CARD_WORDS], b[DOTR_SMALL_CARD_WORDS];
    for(unsigned i=0; i<256; ++i) {
        const uint8_t *p = full+4*i;
        palette[i] = (p[3]>>7)<<15 | (p[2]>>3)<<10 | (p[1]>>3)<<5 | (p[0]>>3);
    }
    for(unsigned i=0; i<871; ++i) {
        unsigned role = i%7, skin = duel_card_skin_roles[role];
        dotr_duel_card_material_t m = {.face=DOTR_CARD_FACE, .picture=i, .skin=role,
            .level=i%13, .attack=i*7, .defense=i*11, .show_stats=true};
        const uint8_t *picture = pictures+i*DOTR_CARD_ART_BYTES;
        dotr_duel_card_art_view_t art = {picture, DOTR_CARD_ART_BYTES, i};
        memcpy(a, full+duel_card_skin_ranges[skin].offset, DOTR_CARD_SKIN_BYTES);
        memset(b, 0xa5, sizeof(b));
        memcpy(b, compact+hand_skins[skin].offset, hand_skins[skin].logical_bytes);
        dotr_duel_card_skin_view_t view = {(const uint8_t *)a,palette,m.face,role,false};
        assert(!dotr_duel_small_card_canvas(a, DOTR_SMALL_CARD_WORDS, &m, &view, &art));
        view.pixels = (const uint8_t *)b;
        view.cropped = true;
        assert(!dotr_duel_small_card_canvas(b, DOTR_SMALL_CARD_WORDS, &m, &view, &art));
        assert(!memcmp(a,b,sizeof(a)));
        for(unsigned y=0; y<96; ++y)
            for(unsigned x=0; x<96; ++x) {
                unsigned u = (2*x+1)*128/192, v = (2*y+1)*128/192;
                unsigned n = 8*picture[2048+2*spread(u)+spread(v)];
                uint16_t color = 0x8000 | picture[n] | picture[n+1]<<8;
                assert(b[2*spread(12+x)+spread(19+y)] == color);
            }
    }
    puts("871 hand faces: exact crop and picture samples");
}

static void load(const char *path, void *dst, size_t n) {
    FILE *file = fopen(path, "rb");
    assert(file && fread(dst, 1, n, file) == n && fgetc(file) == EOF);
    fclose(file);
}

static unsigned char *detail(unsigned range) {
    return details + 2048 * duel_large_card_ranges[range].sector;
}

int main(int argc, char **argv) {
    assert(argc == 7);
    load(argv[1], details, sizeof(details));
    load(argv[2], skins, sizeof(skins));
    load(argv[3], pictures, sizeof(pictures));
    load(argv[4], records, sizeof(records));
    load(argv[5], full, sizeof(full));
    load(argv[6], compact, sizeof(compact));
    hand();
    for(unsigned i=0; i<854; ++i) {
        const unsigned range = duel_large_card_names[i].range;
        const dotr_duel_large_card_detail_t parts = {
            .name_message = DUEL_LARGE_CARD_FIRST_NAME+i, .name_width = duel_large_card_names[i].width,
            .name_mask = detail(range), .name_bytes = duel_large_card_ranges[range].bytes,
            .badge_words = (const void *)detail(DUEL_LARGE_CARD_BADGE_RANGE),
            .digit_masks = detail(DUEL_LARGE_CARD_DIGIT_RANGE),
        };
        for(unsigned variant=0; variant<3; ++variant) {
            dotr_duel_card_material_t m = {
                .large=true, .face=DOTR_CARD_FACE, .name=parts.name_message,
                .picture=i, .alternate_picture=854+i%17, .attribute=i%9,
                .level=i%13, .skin=i%8, .attack=(i*37)%10000, .defense=(i*433)%10000,
                .show_stats=variant!=1, .tint_mode=variant==1 ? 1+i%3 : 0,
                .tint={50,140,219,96}
            };
            unsigned row = variant==2 ? m.alternate_picture : i;
            dotr_duel_card_art_view_t art = {pictures+row*DOTR_CARD_ART_BYTES, DOTR_CARD_ART_BYTES, row};
            uint16_t a[DOTR_FIELD_CARD_WORDS], b[DOTR_FIELD_CARD_WORDS];
            memcpy(a, skins+duel_field_ranges[duel_field_roles[m.skin]].offset, sizeof(a));
            memcpy(b, a, sizeof(a));
            assert(!dotr_duel_field_card_finish(a, DOTR_FIELD_CARD_WORDS, &m, &art, &parts));
            assert(!dotr_duel_field_layers(b, &m, records+i, variant==2 ? &art : NULL));
            for(unsigned n=0; n<DOTR_FIELD_CARD_WORDS; ++n)
                if(a[n]!=b[n]) {
                    fprintf(stderr,"face %u variant %u texel %u: %04x != %04x\n",i,variant,n,a[n],b[n]);
                    return 1;
                }
        }
    }
    puts("854 cards x 3 variants: exact field texture parity");
    return 0;
}
