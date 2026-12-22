#include "title_draw.h"

#include <errno.h>
#include <string.h>

typedef struct {
    int16_t x, y, width, height;
    float u0, v0, u1, v1;
} title_rect_t;

#include "title_draw.generated.h"

enum { MENU = 6, PROMPT, INVERT, ADD };

static void materials(dotr_title_draw_t *draw, const dotr_title_assets_t *assets, unsigned pulse_bank) {
    pvr_poly_cxt_t c;
    for(unsigned i=0; i<=PROMPT; ++i) {
        unsigned bank = i < MENU ? assets->first_bank : i == MENU ? assets->first_bank + 1 : pulse_bank;
        const pvr_txr_surface_t *s = &assets->surfaces[i < MENU ? i : MENU];
        pvr_poly_cxt_txr(&c, PVR_LIST_TR_POLY, PVR_TXRFMT_PAL8BPP | PVR_TXRFMT_8BPP_PAL(bank),
                         s->width, s->height, s->vram, PVR_FILTER_NONE);
        c.txr.env = i < MENU ? PVR_TXRENV_REPLACE : PVR_TXRENV_MODULATEALPHA;
        c.txr.uv_clamp = PVR_UVCLAMP_UV;
        c.gen.culling = PVR_CULLING_NONE;
        c.gen.fog_type = PVR_FOG_DISABLE;
        c.depth.write = PVR_DEPTHWRITE_DISABLE;
        c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
        c.blend.src = i < MENU ? PVR_BLEND_ONE : PVR_BLEND_SRCALPHA;
        c.blend.dst = i < MENU ? PVR_BLEND_ZERO : PVR_BLEND_INVSRCALPHA;
        pvr_poly_compile(&draw->headers[i], &c);
    }
    pvr_poly_cxt_col(&c, PVR_LIST_TR_POLY);
    c.gen.culling = PVR_CULLING_NONE;
    c.gen.fog_type = PVR_FOG_DISABLE;
    c.depth.write = PVR_DEPTHWRITE_DISABLE;
    c.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    c.blend.src = PVR_BLEND_INVDESTCOLOR;
    c.blend.dst = PVR_BLEND_ZERO;
    pvr_poly_compile(&draw->headers[INVERT], &c);
    c.blend.src = c.blend.dst = PVR_BLEND_ONE;
    pvr_poly_compile(&draw->headers[ADD], &c);
}

static int pulse(const dotr_title_assets_t *assets, unsigned bank, uint8_t shade) {
    for(unsigned i=0; i<sizeof(pulse_indices); ++i) {
        unsigned index = pulse_indices[i];
        uint32_t color = (assets->palette[256+index] & 0xff0000ffu) |
                         (uint32_t)pulse_rg[shade][i] << 8;
        if(pvr_set_pal_entries(bank*256 + index, &color, 1) < 0) return errno ? -errno : -EIO;
    }
    return 0;
}

static uint8_t *quad(uint8_t *out, const title_rect_t *r, int row, uint32_t color) {
    for(unsigned i=0; i<4; ++i) {
        const pvr_vertex_t v = {
            .flags = i==3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX,
            .x = r->x + ((i & 1) ? r->width : 0),
            .y = 16 + row + r->y + ((i & 2) ? r->height : 0),
            .z = 0xfffff8 * 0x1p-24f,
            .u = (i & 1) ? r->u1 : r->u0, .v = (i & 2) ? r->v1 : r->v0,
            .argb = color
        };
        memcpy(out,&v,sizeof(v));
        out += sizeof(v);
    }
    return out;
}

static uint8_t *header(uint8_t *out, const pvr_poly_hdr_t *h) {
    memcpy(out,h,sizeof(*h));
    return out + sizeof(*h);
}

static const title_rect_t backdrop[6] = {
    {0,0,512,256,0,0,1,1}, {512,0,128,256,0,0,1,1},
    {0,256,512,128,0,0,1,1}, {512,256,128,128,0,0,1,1},
    {0,384,512,64,0,0,1,1}, {512,384,128,64,0,0,1,1}
};
static const title_rect_t screen = {0,0,640,448,0,0,0,0};

static uint32_t opacity(unsigned a) {
    return ((a * 255u + 64u) >> 7) << 24;
}

enum {
    BACKDROP_BYTES = sizeof(backdrop) / sizeof(backdrop[0]) *
                     (sizeof(pvr_poly_hdr_t) + 4 * sizeof(pvr_vertex_t))
};

static void build_backdrop(dotr_title_draw_t *d) {
    uint8_t *out = d->before;
    for(unsigned i=0; i<sizeof(backdrop)/sizeof(backdrop[0]); ++i)
        out = quad(header(out,&d->headers[i]),&backdrop[i],0,0xffffffff);
}

static void build(dotr_title_draw_t *d, const dotr_title_state_t *s) {
    uint8_t *out = d->before + BACKDROP_BYTES;
    if(s->menu_alpha < 128) {
        unsigned a = ((128 - s->menu_alpha) * s->intensity) >> 7;
        out = quad(header(out,&d->headers[PROMPT]),&prompt_rect,0,opacity(a)|0xffffff);
    }
    d->menu = s->menu_alpha == 128 || !s->prompt_only;
    d->after_bytes = 0;
    if(d->menu) {
        /* ExGetAlphaVal(2): max(0, destination - (128 * As / 128)).
         * The ordered title layer does not need an intermediate depth write. */
        unsigned subtract = (s->menu_alpha * 96) >> 7;
        if(subtract) {
            out = quad(header(out,&d->headers[INVERT]),&screen,0,0xffffffff);
            out = quad(header(out,&d->headers[ADD]),&screen,0,0xff000000 | subtract*0x010101);
            out = quad(header(out,&d->headers[INVERT]),&screen,0,0xffffffff);
        }
        uint32_t alpha = opacity(s->menu_alpha);
        out = header(out,&d->headers[MENU]);
        for(unsigned i=0; i<4; ++i)
            out = quad(out,&label_rects[i],0, alpha | (i == s->selected ? 0xffffff : 0x808080));
        uint8_t *border = header(d->after,&d->headers[MENU]);
        for(unsigned i=0; i<sizeof(border_rects)/sizeof(border_rects[0]); ++i)
            border = quad(border,&border_rects[i],112*s->selected,alpha|0xffffff);
        d->after_bytes = border - d->after;
    }
    d->before_bytes = out - d->before;
}

int dotr_title_draw_prepare(dotr_title_draw_t *d, dotr_title_assets_t *assets, uint32_t medium,
                            unsigned bank, const dotr_title_state_t *s) {
    if(!d || !assets || !s || s->intensity>128 || s->menu_alpha>128 || s->selected>=4 ||
       bank>=4 || bank==assets->first_bank || bank==assets->first_bank+1) return -EINVAL;
    int status = dotr_title_assets_ready(assets,medium);
    if(status < 0) return status;
    if(d->owner != assets || d->generation != assets->generation || d->pulse_bank != bank) {
        materials(d, assets, bank);
        build_backdrop(d);
        d->owner = assets;
        d->generation = assets->generation;
        d->pulse_bank = bank;
        d->valid = d->pulse_valid = false;
    }
    if(s->menu_alpha < 128 && (!d->pulse_valid || s->prompt_shade != d->state.prompt_shade)) {
        d->pulse_valid = false;
        status = pulse(assets,bank,s->prompt_shade);
        if(status < 0) return status;
        d->pulse_valid = true;
    } else if(s->menu_alpha == 128 && s->prompt_shade != d->state.prompt_shade) {
        d->pulse_valid = false;
    }
    if(!d->valid || s->selected != d->state.selected || s->menu_alpha != d->state.menu_alpha ||
       s->prompt_only != d->state.prompt_only || s->intensity != d->state.intensity)
        build(d,s);
    d->state = *s;
    d->valid = true;
    return dotr_title_assets_pin(assets,medium);
}

int dotr_title_draw_emit(const dotr_title_draw_t *d, dotr_title_roses_t roses, void *context) {
    if(!d || !d->valid || (d->menu && !roses)) return -EINVAL;
    int pinned = dotr_title_assets_pinned(d->owner,d->generation);
    if(pinned < 0) return pinned;
    if(pvr_prim(d->before,d->before_bytes) < 0) return errno ? -errno : -EIO;
    if(d->menu) {
        int status = roses(context,d->state.selected);
        if(status < 0) return status;
        if(pvr_prim(d->after,d->after_bytes) < 0) return errno ? -errno : -EIO;
    }
    return 0;
}
