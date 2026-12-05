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

enum { OPENING_EFFECTS = 2, FACE_TEXTURE_BYTES = 256 * 256 * 2 };

typedef struct {
    const char *path;
    uint32_t file_bytes;
    dotr_model_extent_t data;
} opening_file_t;

#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
#include "campaign_opening_palettes.inc"
#endif
static const opening_file_t opening_files[] = {
#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
    { OPENING_SPARK_FILE, DOTR_CAMPAIGN_SPARK_BYTES,
      { .logical_bytes = DOTR_CAMPAIGN_SPARK_BYTES, .stored_bytes = DOTR_CAMPAIGN_SPARK_BYTES,
         .sha256 = OPENING_SPARK_SHA } },
    { OPENING_RIBBON_FILE, DOTR_CAMPAIGN_RIBBON_BYTES,
      { .logical_bytes = DOTR_CAMPAIGN_RIBBON_BYTES, .stored_bytes = DOTR_CAMPAIGN_RIBBON_BYTES,
         .sha256 = OPENING_RIBBON_SHA } },
#else
    { "UI/CAMSPRK.PVR", DOTR_CAMPAIGN_SPARK_BYTES,
      { .logical_bytes = DOTR_CAMPAIGN_SPARK_BYTES, .stored_bytes = DOTR_CAMPAIGN_SPARK_BYTES,
         .sha256 = { 0x1f, 0x0b, 0xbe, 0xee, 0x02, 0xea, 0x47, 0x72,
                     0x7f, 0x88, 0xaf, 0x07, 0xf5, 0xa3, 0x5f, 0x0d,
                     0x43, 0xe3, 0x67, 0xeb, 0xab, 0xc2, 0xdb, 0xd8,
                     0x47, 0x49, 0x82, 0x15, 0x6a, 0xf8, 0xfd, 0x6b } } },
    { "UI/CAMRIBN.PVR", DOTR_CAMPAIGN_RIBBON_BYTES,
      { .logical_bytes = DOTR_CAMPAIGN_RIBBON_BYTES, .stored_bytes = DOTR_CAMPAIGN_RIBBON_BYTES,
         .sha256 = { 0x1c, 0x9a, 0x8c, 0x4d, 0xe6, 0xcb, 0xc4, 0x80,
                     0x50, 0xdd, 0x78, 0xd2, 0x22, 0x46, 0x17, 0x05,
                     0x9f, 0xc5, 0x5f, 0x21, 0xc3, 0x5b, 0x4e, 0xa7,
                     0x51, 0x94, 0x66, 0x15, 0xe0, 0xa9, 0x1f, 0x05 } } },
#endif
    { "UI/CAMSELIM.PVR", FACE_TEXTURE_BYTES,
        { .offset = 0, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0xb0, 0x99, 0x1c, 0x36, 0xff, 0x59, 0x5c, 0x54,
                    0xc9, 0x6f, 0x2c, 0xe9, 0x2e, 0x8a, 0x40, 0x8e,
                    0x22, 0xd7, 0x26, 0xf6, 0x45, 0xed, 0x20, 0x46,
                    0x25, 0xae, 0x6f, 0x95, 0xc6, 0x51, 0x2c, 0xd3
          } } },
    { "UI/CAMSELIM.PVR", FACE_TEXTURE_BYTES,
        { .offset = 32768, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0x84, 0xc4, 0x19, 0xb9, 0xce, 0x70, 0x02, 0x08,
                    0x27, 0x29, 0x41, 0xb5, 0x5f, 0xff, 0x9b, 0x89,
                    0xab, 0xc4, 0xb7, 0xf9, 0x7e, 0xd2, 0x4d, 0xeb,
                    0x5f, 0x4b, 0x33, 0xd7, 0xbb, 0x04, 0xdd, 0x65
          } } },
    { "UI/CAMSELIM.PVR", FACE_TEXTURE_BYTES,
        { .offset = 65536, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0x05, 0x2e, 0xeb, 0x04, 0x75, 0xc6, 0xf7, 0x6d,
                    0xb6, 0x2d, 0xe5, 0xf6, 0x05, 0x4b, 0x81, 0xbf,
                    0xb2, 0xe0, 0x3d, 0xc0, 0x96, 0xe5, 0x3e, 0xf4,
                    0x1a, 0x78, 0x1a, 0xbd, 0x63, 0xb1, 0xd4, 0x0e
          } } },
    { "UI/CAMSELIM.PVR", FACE_TEXTURE_BYTES,
        { .offset = 98304, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0xfd, 0x9f, 0x84, 0x07, 0x38, 0x13, 0x8f, 0x4c,
                    0x3d, 0x98, 0x05, 0x3a, 0x81, 0x40, 0x9b, 0x40,
                    0xe8, 0xcf, 0x63, 0xd9, 0xf0, 0x14, 0x11, 0x96,
                    0x3b, 0x79, 0x24, 0x2c, 0xb9, 0x4a, 0x82, 0x2d
          } } },
    { "UI/CAMKAIBA.PVR", FACE_TEXTURE_BYTES,
        { .offset = 0, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0x3e, 0xad, 0x45, 0x8b, 0xd0, 0x77, 0x09, 0xcf,
                    0x30, 0xa6, 0xe8, 0x1b, 0x6b, 0xd8, 0xd8, 0xd1,
                    0x18, 0xad, 0x3d, 0x2e, 0xc6, 0x38, 0x3c, 0x39,
                    0x8e, 0xaa, 0xcb, 0x41, 0x27, 0x0b, 0x10, 0x2a
          } } },
    { "UI/CAMKAIBA.PVR", FACE_TEXTURE_BYTES,
        { .offset = 32768, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0xd4, 0x94, 0x82, 0x63, 0x1c, 0xbd, 0x25, 0x25,
                    0xcd, 0x6a, 0x45, 0xab, 0x79, 0xb7, 0x3d, 0xab,
                    0xca, 0x60, 0x94, 0x09, 0x34, 0xa4, 0x17, 0x97,
                    0x94, 0xfe, 0x0f, 0xa0, 0xc2, 0xc7, 0x66, 0x95
          } } },
    { "UI/CAMKAIBA.PVR", FACE_TEXTURE_BYTES,
        { .offset = 65536, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0xf0, 0x31, 0xf4, 0xea, 0xd0, 0x49, 0x83, 0x1e,
                    0xda, 0xa7, 0x83, 0x4e, 0x8f, 0x73, 0xfc, 0x7b,
                    0x27, 0x08, 0x6f, 0x44, 0x53, 0x72, 0xd7, 0x89,
                    0xfc, 0x22, 0x79, 0x1b, 0x4f, 0xf5, 0x13, 0xe2
          } } },
    { "UI/CAMKAIBA.PVR", FACE_TEXTURE_BYTES,
        { .offset = 98304, .logical_bytes = DOTR_MODEL_READ_BYTES,
          .stored_bytes = DOTR_MODEL_READ_BYTES,
          .sha256 = {
                    0x0b, 0xce, 0xbd, 0x20, 0xb2, 0xea, 0xa6, 0xd4,
                    0x5e, 0x2e, 0x00, 0x46, 0x40, 0x74, 0x33, 0x83,
                    0x22, 0x06, 0x82, 0xac, 0x4b, 0x70, 0x0d, 0xff,
                    0x8a, 0x35, 0xe3, 0xd1, 0x36, 0x2f, 0x85, 0xd0
          } } },
};

enum { OPENING_FILES = sizeof(opening_files) / sizeof(opening_files[0]) };

static int upload_face(dotr_campaign_opening_media_t *media, const dotr_model_extent_t *extent,
                        const void *data, size_t bytes) {
    const unsigned index = (media->member - OPENING_EFFECTS) / (FACE_TEXTURE_BYTES / DOTR_MODEL_READ_BYTES);
    pvr_txr_surface_t *surface = &media->faces[index];
    if(!extent->offset && pvr_txr_surface_alloc(surface, 256, 256, PVR_TXR_SURFACE_ARGB1555,
                                        PVR_TXR_SURFACE_TWIDDLED, false) < 0)
        return errno ? -errno : -EIO;
    if(pvr_txr_surface_upload_part(surface, extent->offset, data, bytes, PVR_TXR_TRANSFER_CPU) < 0)
        return errno ? -errno : -EIO;
    if(extent->offset + bytes == FACE_TEXTURE_BYTES)
        return dotr_campaign_face_bind(&media->face_bindings[index], index + 1, surface);
    return 0;
}

static int poll_opening_media(dotr_campaign_opening_media_t *media) {
    if(!media->enabled || media->member == OPENING_FILES)
        return 0;
    const opening_file_t *file = &opening_files[media->member];
    if(!media->generation) {
        const int status = dotr_model_begin(&media->reader, file->path,
            file->file_bytes, &file->data, media->scratch, DOTR_MODEL_READ_BYTES,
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
    switch(media->member) {
        case 0:
            status = dotr_campaign_sparks_open(&media->sparks, data, bytes, media->spark_bank);
            break;
        case 1:
            status = dotr_campaign_ribbon_open(&media->ribbon, data, bytes, media->ribbon_bank);
            break;
        default:
            status = upload_face(media, &file->data, data, bytes);
            break;
    }
    const int released = dotr_model_release(&media->reader, media->generation);
    if(released < 0)
        return released;
    media->acquired = false;
    media->generation = 0;
    if(status < 0)
        return status == -EAGAIN ? -EIO : status;
    if(++media->member != OPENING_FILES)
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
     * opening media may reuse the scratch. Publish the complete set together. */
    if(status == 0)
        status = poll_opening_media(&entry->media);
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
        .faces = entry->media.face_bindings,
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

static int drain_opening_media(dotr_campaign_opening_media_t *media) {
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
    int status = drain_opening_media(media);
    if(status < 0)
        return status;
    media->generation = 0;
    media->acquired = false;
    status = dotr_campaign_stone_scene_close(&entry->scene);
    if(status < 0)
        return status;

    dotr_campaign_sparks_close(&media->sparks);
    dotr_campaign_ribbon_close(&media->ribbon);
    for(unsigned i = 0; i < sizeof(media->faces) / sizeof(media->faces[0]); ++i) {
        if(media->faces[i].vram)
            pvr_txr_surface_release(&media->faces[i]);
    }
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
#ifdef DOTR_DREAMCAST_CAMPAIGN_OPENING
                mode->palette != 0 || mode->spark_palette != 0 || mode->ribbon_palette != 3
#else
                mode->palette == mode->spark_palette || mode->palette == mode->ribbon_palette ||
                mode->spark_palette == mode->ribbon_palette
#endif
                ))
        return -EINVAL;
    installed = mode;
    return 0;
}

int dotr_campaign_opening_mode_selected(void) {
    return installed != NULL;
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
    const uint32_t medium = mode->medium(mode->context);
    const int status = dotr_campaign_stone_entry_poll(mode->entry, medium);
    if(status || !mode->prepare_ui)
        return status;
    return mode->prepare_ui(mode->context, medium);
}
