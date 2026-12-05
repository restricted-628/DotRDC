#include "campaign_stone_entry.h"
#include "dreamcast/campaign_opening_slots.h"

#include <errno.h>

_Static_assert((int)DOTR_CAMPAIGN_STONE_COUNT == (int)DOTR_OPENING_STONE_SLOTS,
               "opening slot map");

typedef struct {
    dotr_campaign_stone_scene_t *scene;
    uint32_t medium;
    unsigned palette;
    void *scratch;
    size_t capacity;
    dotr_model_verify_t verify;
} start_t;

static int begin_scene(void *context) {
    const start_t *start = context;
    return dotr_campaign_stone_scene_begin(start->scene, start->medium, start->palette,
        start->scratch, start->capacity, start->verify);
}

int dotr_campaign_stone_entry_begin(dotr_campaign_stone_entry_t *entry, uint32_t medium,
    unsigned palette, void *scratch, size_t capacity, dotr_model_verify_t verify) {
    if(!entry)
        return -EINVAL;
    if(entry->requested)
        return -EBUSY;
    entry->requested = true;
    start_t start = {&entry->scene, medium, palette, scratch, capacity, verify};
    entry->failure = dotr_szmodel_opening_request(begin_scene, &start);
    return entry->failure;
}

static const struct {
    const char *path;
    dotr_model_extent_t data;
} effect_files[] = {
    { "UI/CAMSPRK.PVR",
      { .logical_bytes = DOTR_CAMPAIGN_SPARK_BYTES, .stored_bytes = DOTR_CAMPAIGN_SPARK_BYTES,
         .sha256 = { 0x1f, 0x0b, 0xbe, 0xee, 0x02, 0xea, 0x47, 0x72,
                     0x7f, 0x88, 0xaf, 0x07, 0xf5, 0xa3, 0x5f, 0x0d,
                     0x43, 0xe3, 0x67, 0xeb, 0xab, 0xc2, 0xdb, 0xd8,
                     0x47, 0x49, 0x82, 0x15, 0x6a, 0xf8, 0xfd, 0x6b } } },
    { "UI/CAMRIBN.PVR",
      { .logical_bytes = DOTR_CAMPAIGN_RIBBON_BYTES, .stored_bytes = DOTR_CAMPAIGN_RIBBON_BYTES,
         .sha256 = { 0x1c, 0x9a, 0x8c, 0x4d, 0xe6, 0xcb, 0xc4, 0x80,
                     0x50, 0xdd, 0x78, 0xd2, 0x22, 0x46, 0x17, 0x05,
                     0x9f, 0xc5, 0x5f, 0x21, 0xc3, 0x5b, 0x4e, 0xa7,
                     0x51, 0x94, 0x66, 0x15, 0xe0, 0xa9, 0x1f, 0x05 } } },
};

enum { OPENING_EFFECTS = sizeof(effect_files) / sizeof(effect_files[0]) };

static int poll_effects(dotr_campaign_opening_media_t *media) {
    if(!media->enabled || media->member == OPENING_EFFECTS)
        return 0;
    const dotr_model_extent_t *extent = &effect_files[media->member].data;
    if(!media->generation) {
        const int status = dotr_model_begin(&media->reader, effect_files[media->member].path,
            extent->stored_bytes, extent, media->scratch, DOTR_MODEL_READ_BYTES,
            media->verify, &media->generation);
        if(status < 0)
            return status;
    }

    int status = dotr_model_poll(&media->reader, media->generation);
    if(status < 0)
        return status;
    const void *data;
    size_t bytes;
    status = dotr_model_acquire(&media->reader, media->generation, &data, &bytes);
    if(status < 0)
        return status;
    media->acquired = true;
    status = media->member == 0
        ? dotr_campaign_sparks_open(&media->sparks, data, bytes, media->spark_bank)
        : dotr_campaign_ribbon_open(&media->ribbon, data, bytes, media->ribbon_bank);
    const int released = dotr_model_release(&media->reader, media->generation);
    if(released < 0)
        return released;
    media->acquired = false;
    media->generation = 0;
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    if(++media->member != OPENING_EFFECTS)
        return -EAGAIN;
    media->scratch = NULL;
    return 0;
}

int dotr_campaign_stone_entry_poll(dotr_campaign_stone_entry_t *entry, uint32_t medium) {
    if(!entry || !entry->requested || entry->closing)
        return -ENOENT;
    if(entry->failure)
        return entry->failure;
    int status = dotr_campaign_stone_scene_poll(&entry->scene, medium);
    /* The model loader has retired its final read and upload before the
     * effects may take the same scratch. Publication opens both together. */
    if(status == 0)
        status = poll_effects(&entry->media);
    if(status == 0 && !entry->published) {
        dotr_campaign_stone_scene_view_t view;
        status = dotr_campaign_stone_scene_acquire(&entry->scene, medium, &view);
        if(status == 0) {
            const dotr_model_node_sphere_t *roots[DOTR_CAMPAIGN_STONE_COUNT];
            for(unsigned i = 0; i < DOTR_CAMPAIGN_STONE_COUNT; ++i)
                roots[i] = view.models[i]->asset->root;
            status = dotr_szmodel_opening_publish(roots, view.models[3]->asset->motion[0].frames);
            entry->published = status == 0;
            const int released = dotr_campaign_stone_scene_release(&entry->scene, view.lease);
            if(status == 0)
                status = released;
        }
    }
    if(status < 0 && status != -EAGAIN)
        entry->failure = status;
    return status;
}

int dotr_campaign_stone_entry_acquire(dotr_campaign_stone_entry_t *entry, uint32_t medium,
                                    dotr_campaign_opening_view_t *out) {
    if(!entry || !out)
        return -EINVAL;
    if(!entry->requested || entry->closing || !entry->media.enabled)
        return -ENOENT;
    if(entry->failure)
        return entry->failure;
    if(!entry->published)
        return -EAGAIN;
    dotr_campaign_opening_view_t view = {
        .sparks = &entry->media.sparks, .ribbon = &entry->media.ribbon,
    };
    const int status = dotr_campaign_stone_scene_acquire(&entry->scene, medium, &view.stone);
    if(status == 0)
        *out = view;
    return status;
}

int dotr_campaign_stone_entry_activate(const dotr_campaign_stone_entry_t *entry, uint32_t lease) {
    if(!entry || !entry->media.enabled)
        return -EINVAL;
    int status = dotr_campaign_stone_scene_activate(&entry->scene, lease);
    if(status == 0)
        status = dotr_campaign_sparks_activate(&entry->media.sparks);
    if(status == 0)
        status = dotr_campaign_ribbon_activate(&entry->media.ribbon);
    return status;
}

int dotr_campaign_stone_entry_release(dotr_campaign_stone_entry_t *entry, uint32_t lease) {
    if(!entry)
        return -EINVAL;
    return dotr_campaign_stone_scene_release(&entry->scene, lease);
}

static int drain_effects(dotr_campaign_opening_media_t *media) {
    if(!media->generation)
        return 0;
    if(media->acquired)
        return dotr_model_release(&media->reader, media->generation);
    if(!media->cancelled) {
        const int status = dotr_model_cancel(&media->reader, media->generation);
        if(status < 0 && status != -EALREADY)
            return status;
        media->cancelled = true;
    }
    const int status = dotr_model_discard(&media->reader, media->generation);
    return status == -EBUSY ? -EAGAIN : status;
}

int dotr_campaign_stone_entry_close(dotr_campaign_stone_entry_t *entry) {
    if(!entry)
        return -EINVAL;
    entry->closing = true;
    if(entry->published) {
        dotr_szmodel_opening_retire();
        entry->published = false;
    }
    dotr_campaign_opening_media_t *media = &entry->media;
    int status = drain_effects(media);
    if(status < 0)
        return status;
    media->generation = 0;
    media->acquired = false;
    status = dotr_campaign_stone_scene_close(&entry->scene);
    if(status < 0)
        return status;

    dotr_campaign_sparks_close(&media->sparks);
    dotr_campaign_ribbon_close(&media->ribbon);
    media->enabled = media->cancelled = false;
    media->member = 0;
    media->scratch = NULL;
    entry->requested = entry->closing = false;
    entry->failure = 0;
    return 0;
}

static const dotr_campaign_stone_mode_t *installed;

int dotr_campaign_opening_mode_install(const struct dotr_campaign_stone_mode *mode) {
    if(installed && installed->entry->requested)
        return -EBUSY;
    if(mode && (!mode->entry || !mode->medium || !mode->verify || !mode->scratch ||
                ((uintptr_t)mode->scratch & 31u) || mode->capacity < DOTR_MODEL_READ_BYTES ||
                mode->palette >= 4 || mode->spark_palette >= 4 || mode->ribbon_palette >= 4 ||
                mode->palette == mode->spark_palette || mode->palette == mode->ribbon_palette ||
                mode->spark_palette == mode->ribbon_palette))
        return -EINVAL;
    installed = mode;
    return 0;
}

int dotr_campaign_opening_mode_begin(void) {
    const dotr_campaign_stone_mode_t *mode = installed;
    if(!mode)
        return 0;
    const int status = dotr_campaign_stone_entry_begin(mode->entry, mode->medium(mode->context),
        mode->palette, mode->scratch, mode->capacity, mode->verify);
    if(status < 0)
        return status;
    dotr_campaign_opening_media_t *media = &mode->entry->media;
    media->scratch = mode->scratch;
    media->verify = mode->verify;
    media->spark_bank = mode->spark_palette;
    media->ribbon_bank = mode->ribbon_palette;
    media->enabled = true;
    return 1;
}

int dotr_campaign_opening_mode_poll(void) {
    const dotr_campaign_stone_mode_t *mode = installed;
    if(!mode || !mode->entry->requested)
        return 0;
    return dotr_campaign_stone_entry_poll(mode->entry, mode->medium(mode->context));
}
