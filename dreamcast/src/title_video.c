#include "dotr/title_video.h"

#include <dc/biosfont.h>
#include <dc/video.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480
#define BACKGROUND_BYTES (SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t))
#define MENU_WIDTH 256
#define MENU_HEIGHT 256
#define MENU_PIXELS (MENU_WIDTH * MENU_HEIGHT)

static uint16_t *background;
static uint16_t *menu_rgb;
static uint8_t *menu_alpha;
static bool authentic_background;
static bool authentic_menu;

static uint16_t rgb565(unsigned red, unsigned green, unsigned blue) {
    return (uint16_t)(((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3));
}

static void fill_rect(int x, int y, int width, int height, uint16_t color) {
    int row;
    int column;

    for(row = 0; row < height; ++row) {
        uint16_t *line = vram_s + ((y + row) * SCREEN_WIDTH) + x;
        for(column = 0; column < width; ++column) {
            line[column] = color;
        }
    }
}

static void stroke_rect(int x, int y, int width, int height, int thickness, uint16_t color) {
    fill_rect(x, y, width, thickness, color);
    fill_rect(x, y + height - thickness, width, thickness, color);
    fill_rect(x, y, thickness, height, color);
    fill_rect(x + width - thickness, y, thickness, height, color);
}

static void draw_ring(int center_x, int center_y, int radius, int thickness, uint16_t color) {
    int x;
    int y;
    int outer = radius * radius;
    int inner_radius = radius - thickness;
    int inner = inner_radius * inner_radius;
    for(y = -radius; y <= radius; ++y) {
        for(x = -radius; x <= radius; ++x) {
            int distance = x * x + y * y;
            if(distance <= outer && distance >= inner) {
                vram_s[(center_y + y) * SCREEN_WIDTH + center_x + x] = color;
            }
        }
    }
}

static void draw_diamond(int center_x, int center_y, int radius, uint16_t color) {
    int x;
    int y;
    for(y = -radius; y <= radius; ++y) {
        int half_width = radius - abs(y);
        for(x = -half_width; x <= half_width; ++x) {
            vram_s[(center_y + y) * SCREEN_WIDTH + center_x + x] = color;
        }
    }
}

static void blit_scaled(
    int source_x,
    int source_y,
    int source_width,
    int source_height,
    int destination_x,
    int destination_y,
    int destination_width,
    int destination_height
) {
    int x;
    int y;

    if(!authentic_menu) {
        return;
    }

    for(y = 0; y < destination_height; ++y) {
        int source_row = source_y + (y * source_height) / destination_height;
        int screen_y = destination_y + y;
        if(screen_y < 0 || screen_y >= SCREEN_HEIGHT) {
            continue;
        }
        for(x = 0; x < destination_width; ++x) {
            int source_column = source_x + (x * source_width) / destination_width;
            int screen_x = destination_x + x;
            int source_index = source_row * MENU_WIDTH + source_column;
            if(screen_x >= 0 && screen_x < SCREEN_WIDTH && menu_alpha[source_index] >= 128) {
                vram_s[screen_y * SCREEN_WIDTH + screen_x] = menu_rgb[source_index];
            }
        }
    }
}

static void draw_centered(int y, const char *text, int opaque) {
    size_t width = strlen(text) * BFONT_THIN_WIDTH;
    int x = (SCREEN_WIDTH - (int)width) / 2;
    bfont_draw_str(vram_s + (y * SCREEN_WIDTH) + x, SCREEN_WIDTH, opaque, text);
}

static void make_fallback_background(void) {
    int x;
    int y;

    for(y = 0; y < SCREEN_HEIGHT; ++y) {
        for(x = 0; x < SCREEN_WIDTH; ++x) {
            unsigned red = 10u + (unsigned)(y / 16);
            unsigned green = 2u + (unsigned)(y / 40);
            unsigned blue = 18u + (unsigned)(x / 32);
            background[y * SCREEN_WIDTH + x] = rgb565(red, green, blue);
        }
    }
}

static bool load_exact(const char *path, void *destination, size_t size) {
    FILE *file = fopen(path, "rb");
    size_t loaded;
    if(!file) {
        return false;
    }
    loaded = fread(destination, 1, size, file);
    fclose(file);
    return loaded == size;
}

bool title_video_init(
    const char *background_path,
    const char *menu_rgb_path,
    const char *menu_alpha_path
) {
    FILE *file;

    vid_set_mode(DM_640x480 | DM_MULTIBUFFER, PM_RGB565);
    bfont_set_encoding(BFONT_CODE_ISO8859_1);

    background = malloc(BACKGROUND_BYTES);
    if(!background) {
        return false;
    }

    file = fopen(background_path, "rb");
    if(file) {
        size_t loaded = fread(background, 1, BACKGROUND_BYTES, file);
        fclose(file);
        if(loaded == BACKGROUND_BYTES) {
            authentic_background = true;
        }
        else {
            printf("Title background has the wrong size; using fallback.\n");
        }
    }
    else {
        printf("Title background not found; using fallback.\n");
    }

    if(!authentic_background) {
        make_fallback_background();
    }

    menu_rgb = malloc(MENU_PIXELS * sizeof(uint16_t));
    menu_alpha = malloc(MENU_PIXELS);
    if(menu_rgb && menu_alpha
        && load_exact(menu_rgb_path, menu_rgb, MENU_PIXELS * sizeof(uint16_t))
        && load_exact(menu_alpha_path, menu_alpha, MENU_PIXELS)) {
        authentic_menu = true;
    }
    else {
        printf("Authentic menu atlas not found; using fallback labels.\n");
        free(menu_rgb);
        free(menu_alpha);
        menu_rgb = NULL;
        menu_alpha = NULL;
    }
    return true;
}

void title_video_render(const dotr_app_t *app, uint64_t now_ms) {
    static const int menu_y[DOTR_MENU_ITEM_COUNT] = {60, 180, 300, 420};
    int index;

    memcpy(vram_s, background, BACKGROUND_BYTES);

    if(app->phase == DOTR_PHASE_OPENING) {
        draw_centered(224, "OPENING MOVIE", 0);
        return;
    }

    if(!authentic_background) {
        draw_centered(88, "YU-GI-OH!", 0);
        draw_centered(120, "THE DUELISTS OF THE ROSES", 0);
    }

    if(app->phase == DOTR_PHASE_TITLE_PROMPT) {
        if(((now_ms / 500u) & 1u) == 0u) {
            if(authentic_menu) {
                blit_scaled(0, 192, 186, 16, 227, 386, 186, 17);
            }
            else {
                draw_centered(386, "PRESS START BUTTON", 0);
            }
        }
        if(!authentic_background) {
            draw_centered(438, "(C) 1996 KAZUKI TAKAHASHI", 0);
        }
        return;
    }

    if(app->phase == DOTR_PHASE_TITLE_MENU) {
        for(index = 0; index < DOTR_MENU_ITEM_COUNT; ++index) {
            int y = menu_y[index];
            const char *name = dotr_menu_item_name((dotr_menu_item_t)index);
            if(authentic_menu) {
                int top = y - 26;
                blit_scaled(0, index * 48, 256, 48, 192, top, 256, 52);
                if(index == (int)app->selected_item) {
                    uint16_t gold = rgb565(214, 170, 42);
                    stroke_rect(178, top - 8, 284, 68, 3, gold);
                    draw_ring(190, y, 24, 4, gold);
                    draw_ring(450, y, 24, 4, gold);
                    draw_diamond(190, y, 11, rgb565(190, 22, 104));
                    draw_diamond(450, y, 11, rgb565(54, 182, 144));
                }
            }
            else {
                if(index == (int)app->selected_item) {
                    fill_rect(184, y - 6, 272, BFONT_HEIGHT + 12, rgb565(18, 58, 76));
                }
                draw_centered(y, name, 0);
            }
        }
        return;
    }

    if(app->phase == DOTR_PHASE_FEATURE_STUB) {
        draw_centered(280, dotr_menu_item_name(app->chosen_item), 0);
        draw_centered(328, "IMPLEMENTATION MILESTONE PENDING", 0);
        draw_centered(376, "PRESS B TO RETURN", 0);
    }
}

void title_video_shutdown(void) {
    free(background);
    free(menu_rgb);
    free(menu_alpha);
    background = NULL;
    menu_rgb = NULL;
    menu_alpha = NULL;
    authentic_background = false;
    authentic_menu = false;
}
