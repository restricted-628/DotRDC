#include "scene_bank.h"
#include "scene_banks.inc"
#include <errno.h>
#include <string.h>

/* Reserve a write loan, not another texture. The scene owns allocation
   lifetime and its already compiled headers must keep stable addresses. */
static int reserve(void *context, const ovl_bank_catalog_t *catalog,
                   const ovl_bank_asset_t *asset, void **cookie, void **dst, size_t *capacity) {
    dotr_scene_writer_t *writer = context;
    const dotr_scene_recipe_t *recipe = writer->recipe;
    unsigned index = asset->id - 2;
    if(catalog != recipe->catalog || index >= recipe->count ||
       asset->compressed || asset->span != asset->bytes) {
        errno = EINVAL;
        return -1;
    }
    pvr_txr_surface_t *s = &writer->surfaces[index];
    unsigned w = asset->layout >> 16, h = asset->layout & 65535;
    if(!s->vram && pvr_txr_surface_alloc(s, w, h, recipe->format,
                                         PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return -1;
    if(!s->vram || s->width != w || s->height != h || s->format != recipe->format ||
       s->layout != PVR_TXR_SURFACE_TWIDDLED || s->byte_size != asset->bytes) {
        errno = EINVAL;
        return -1;
    }
    *cookie = s;
    *dst = s->vram;
    *capacity = s->capacity;
    return 0;
}

static int reject_copy(void *ctx, void *cookie, size_t off, const void *src, size_t len) {
    (void)ctx; (void)cookie; (void)off; (void)src; (void)len;
    errno = ENOTSUP;
    return -1;
}

/* No independently owned GPU handles. Publication and release of these
   exclusive loans are atomic at the enclosing scene's readiness boundary. */
static int end_loan(void *ctx, void *cookie) {
    (void)ctx; (void)cookie;
    return 0;
}

static int fault(void) {
    /* A terminal libOVL error must not be mistaken for another poll. */
    return errno == EAGAIN ? -EBUSY : errno ? -errno : -EIO;
}

int dotr_scene_bank_drain(dotr_scene_writer_t *writer) {
    if(writer->bank && ovl_bank_retire(&writer->bank) < 0)
        return errno == EAGAIN || errno == EBUSY ? -EAGAIN : fault();
    *writer = (dotr_scene_writer_t){0};
    return 0;
}

static int copy_palette(dotr_scene_writer_t *writer, void *palette, size_t bytes) {
    ovl_bank_group_t group = {0};
    ovl_bank_token_t token = {0};
    ovl_bank_view_t view;
    if(ovl_bank_activate(&group, writer->bank) < 0)
        return fault();
    int rc = 0;
    const unsigned offset = writer->recipe->palette_offset;
    if(ovl_bank_acquire(&group, &token) < 0 || ovl_bank_get(&token, 1, &view) < 0)
        rc = fault();
    else if(!view.data || offset > view.asset->bytes || bytes > view.asset->bytes - offset)
        rc = -EBADMSG;
    else
        memcpy(palette, (const uint8_t *)view.data + offset, bytes);
    if(token.bank && ovl_bank_release(&token) < 0)
        rc = fault();
    if(ovl_bank_deactivate(&group) < 0)
        rc = fault();
    return rc;
}

int dotr_scene_bank_step(dotr_scene_writer_t *writer, const dotr_scene_recipe_t *recipe,
                         pvr_txr_surface_t *surfaces, unsigned count,
                         void *palette, size_t palette_bytes) {
    if(count != recipe->count || !!palette != !!palette_bytes ||
       recipe->catalog->count != count + !!palette)
        return -EINVAL;
    if(!writer->bank) {
        const ovl_bank_options_t options = {
            .ram_limit = 5120, .verify_bytes = 32768, .timeout_ms = 3000,
            .textures = {writer, reserve, reject_copy, end_loan, end_loan},
        };
        writer->recipe = recipe;
        writer->surfaces = surfaces;
        if(ovl_bank_prepare_async(&writer->bank, recipe->path, recipe->catalog, &options) < 0)
            return fault();
    } else if(writer->recipe != recipe || writer->surfaces != surfaces)
        return -EBUSY;
    int rc = ovl_bank_poll(writer->bank);
    if(rc < 0) return fault();
    if(!rc) return -EAGAIN;
    if(palette && (rc = copy_palette(writer, palette, palette_bytes)) < 0)
        return rc;
    return dotr_scene_bank_drain(writer);
}
