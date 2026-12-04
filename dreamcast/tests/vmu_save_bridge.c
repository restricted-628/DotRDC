/* Host boundary test: real game bridge and codecs, modeled VMU transport. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dc/maple.h>
#include <dc/video.h>
#include <dc/vmu_pkg.h>
#include <dc/vmufs.h>
#include <kos/fs.h>
#include "dreamcast/save.h"

int dotr_card_service_ready(void);
int dotr_card_service_end(void);

enum { BLOCK_BYTES = 512, CARD_BUFFER_BYTES = 130 * BLOCK_BYTES };

struct card {
    maple_device_t device;
    uint8_t disk[CARD_BUFFER_BYTES];
    size_t bytes;
    bool connected;
    unsigned free_blocks;
};

struct vmufs_request {
    vmufs_request_status_t status;
    struct card *card;
    const uint8_t *borrowed;
    size_t bytes;
    int flags;
    bool active;
};

static struct card cards[2];
static struct vmufs_request save;
static unsigned submissions;
static bool refuse_submit, refuse_destroy;

static struct card *card_for(maple_device_t *device) {
    assert(device == &cards[0].device || device == &cards[1].device);
    return device == &cards[0].device ? &cards[0] : &cards[1];
}

maple_device_t *maple_enum_dev(int port, int unit) {
    assert(unit == 1 && (unsigned)port < 2);
    return cards[port].connected ? &cards[port].device : NULL;
}

file_t fs_open(const char *name, int mode) {
    assert(!strcmp(name, "/vmu") && mode == (O_RDONLY | O_DIR));
    return 1;
}

int fs_close(file_t fd) {
    assert(fd == 1);
    return 0;
}

int vmufs_get_volume_info(maple_device_t *device, vmufs_volume_info_t *out) {
    const struct card *card = card_for(device);
    *out = (vmufs_volume_info_t){ .state = VMUFS_VOLUME_READY };
    out->validation.free_blocks = card->free_blocks;
    return 0;
}

int vmufs_get_file_info(maple_device_t *device, const char *name, vmu_dir_t *out) {
    assert(!strcmp(name, "DOTR-SAVE"));
    if(card_for(device)->bytes == 0) {
        errno = ENOENT;
        return -1;
    }
    memset(out, 0, sizeof(*out));
    return 0;
}

int vmufs_read(maple_device_t *device, const char *name, void **output, int *bytes) {
    struct card *card = card_for(device);
    assert(!strcmp(name, "DOTR-SAVE"));
    if(!card->connected || !card->bytes) {
        errno = ENOENT;
        return -1;
    }
    *output = malloc(card->bytes);
    assert(*output);
    memcpy(*output, card->disk, card->bytes);
    *bytes = (int)card->bytes;
    return 0;
}

vmufs_request_t *vmufs_write_async(maple_device_t *device, const char *name,
                                  const void *data, size_t bytes, int flags,
                                  vmufs_request_callback_t callback, void *cookie) {
    assert(!strcmp(name, "DOTR-SAVE") && !callback && !cookie && !save.active);
    assert(bytes > sizeof(vmu_hdr_t) && bytes <= CARD_BUFFER_BYTES);
    if(refuse_submit) {
        errno = ENODEV;
        return NULL;
    }
    save = (struct vmufs_request){
        .status = { .state = VMUFS_REQUEST_QUEUED },
        .card = card_for(device), .borrowed = data, .bytes = bytes,
        .flags = flags, .active = true,
    };
    ++submissions;
    return &save;
}

vmufs_request_t *vmufs_get_volume_info_async(maple_device_t *device,
                                            vmufs_volume_info_t *info,
                                            vmufs_request_callback_t callback, void *cookie) {
    (void)device;
    (void)info;
    (void)callback;
    (void)cookie;
    abort();  /* This fixture covers file requests. */
}

int vmufs_request_get_status(const vmufs_request_t *req, vmufs_request_status_t *out) {
    assert(req == &save && save.active);
    *out = save.status;
    return 0;
}

int vmufs_request_wait(vmufs_request_t *req, uint32_t timeout,
                       vmufs_request_status_t *out) {
    assert(timeout == 0 && req->status.state >= VMUFS_REQUEST_COMPLETE);
    return vmufs_request_get_status(req, out);
}

static void verify_borrow(void) {
    vmu_pkg_t pkg;
    /* The parser borrows field pointers and does not mutate the source. */
    assert(vmu_pkg_parse((uint8_t *)save.borrowed, save.bytes, &pkg) == 0);
    assert(!strcmp(pkg.app_id, "DotRDC"));
}

int vmufs_request_destroy(vmufs_request_t *req) {
    assert(req == &save && save.active && save.status.state >= VMUFS_REQUEST_COMPLETE);
    verify_borrow();  /* ASan checks the bridge retains the package through destroy. */
    if(refuse_destroy) {
        errno = EBUSY;
        return -1;
    }
    save.active = false;
    return 0;
}

void vid_waitvbl(void) { abort(); }
int vid_get_scanout_status(vid_scanout_status_t *out) { (void)out; abort(); }
int *sceGsGetGParam(void) { abort(); }

static void retire(vmufs_request_state_t state, int result, int error, bool committed) {
    assert(save.active);
    verify_borrow();
    if(committed) {
        assert(save.card->connected);
        assert(!save.card->bytes || (save.flags & VMUFS_OVERWRITE));
        size_t rounded = (save.bytes + BLOCK_BYTES - 1) & ~(size_t)(BLOCK_BYTES - 1);
        memset(save.card->disk, 0, rounded);
        memcpy(save.card->disk, save.borrowed, save.bytes);
        save.card->bytes = rounded;
    }
    save.status = (vmufs_request_status_t){
        .state = state, .result = result, .error = error, .committed = committed,
    };
}

static uint8_t first[DOTR_SAVE_BYTES], second[DOTR_SAVE_BYTES], readback[DOTR_SAVE_BYTES];

static void expect_record(int port, const uint8_t *record) {
    assert(dotr_vms_load(port, readback));
    assert(!memcmp(readback, record, DOTR_SAVE_BYTES));
}

static void test_commit_and_interruption(void) {
    assert(dotr_vms_exists(0) == 0 && dotr_vms_exists(1) == 0);
    assert(dotr_vms_write(0, first, NULL) == 0);
    assert(save.flags == 0 && save.card == cards);
    assert((save.bytes + BLOCK_BYTES - 1) / BLOCK_BYTES == dotr_vms_blocks(first));
    assert(dotr_vms_finish(0) == 0 && dotr_vms_writing());
    save.status.state = VMUFS_REQUEST_RUNNING;
    assert(dotr_vms_finish(0) == 0);
    assert(dotr_vms_write(1, second, NULL) == -1 && submissions == 1);
    retire(VMUFS_REQUEST_COMPLETE, 0, 0, true);
    refuse_destroy = true;
    assert(dotr_vms_finish(0) == 0 && dotr_vms_writing());
    refuse_destroy = false;
    assert(dotr_vms_finish(0) == 1 && !dotr_vms_writing());
    expect_record(0, first);
    assert(dotr_vms_exists(1) == 0);

    assert(dotr_vms_write(0, second, first) == 0 && save.flags == VMUFS_OVERWRITE);
    retire(VMUFS_REQUEST_CANCELLED, -1, ECANCELED, false);
    assert(dotr_vms_finish(0) == -1 && !dotr_vms_writing());
    expect_record(0, first);

    assert(dotr_vms_write(0, second, first) == 0 && save.flags == VMUFS_OVERWRITE);
    retire(VMUFS_REQUEST_ERROR, -8, EIO, true);
    assert(dotr_vms_finish(0) == 1 && !dotr_vms_writing());
    expect_record(0, second);
    assert(dotr_vms_write(0, first, first) == -1 && submissions == 3);
}

static void test_media_failures(void) {
    size_t saved_bytes = cards[0].bytes;
    cards[0].connected = false;
    assert(dotr_vms_exists(0) == -1 && !dotr_vms_load(0, readback));
    assert(dotr_vms_fits(0, first) == -1 && dotr_vms_write(0, first, NULL) == -1);
    cards[0].connected = true;

    cards[0].free_blocks = dotr_vms_blocks(first) - 1;
    assert(dotr_vms_fits(0, first) == 0);
    /* Free space can change after a successful preflight. Check terminal status. */
    assert(dotr_vms_write(0, first, second) == 0);
    retire(VMUFS_REQUEST_ERROR, -7, ENOSPC, false);
    assert(dotr_vms_finish(0) == -2);
    expect_record(0, second);

    refuse_submit = true;
    assert(dotr_vms_write(0, first, second) == -1 && !dotr_vms_writing());
    refuse_submit = false;

    unsigned before_invalid = submissions;
    cards[0].disk[sizeof(vmu_hdr_t)] ^= 1;
    assert(!dotr_vms_load(0, readback));
    assert(dotr_vms_write(0, first, second) == -1);
    cards[0].disk[sizeof(vmu_hdr_t)] ^= 1;
    cards[0].bytes = sizeof(vmu_hdr_t) - 1;
    assert(!dotr_vms_load(0, readback));
    assert(dotr_vms_write(0, first, second) == -1);
    assert(submissions == before_invalid);
    cards[0].bytes = saved_bytes;
    expect_record(0, second);
}

static void test_foreign_package(void) {
    const uint8_t payload[] = { 1, 2, 3, 4 };
    vmu_pkg_t package = { .app_id = "OtherGame", .data_len = sizeof(payload),
                          .data = (uint8_t *)payload };
    uint8_t *file;
    int bytes;
    assert(vmu_pkg_build(&package, &file, &bytes) == 0);
    assert(bytes <= BLOCK_BYTES);
    memset(cards[1].disk, 0, BLOCK_BYTES);
    memcpy(cards[1].disk, file, (size_t)bytes);
    cards[1].bytes = BLOCK_BYTES;

    unsigned before = submissions;
    assert(dotr_vms_exists(1) == 1 && !dotr_vms_load(1, readback));
    assert(dotr_vms_write(1, first, second) == -1 && submissions == before);
    assert(!memcmp(file, cards[1].disk, (size_t)bytes));
    free(file);
    cards[1].bytes = 0;
}

int main(void) {
    for(unsigned i = 0; i < 2; ++i) {
        cards[i].device.info.functions = MAPLE_FUNC_MEMCARD;
        cards[i].connected = true;
        cards[i].free_blocks = 200;
    }
    first[17] = 0x31;
    second[17] = 0x52;
    second[DOTR_SAVE_BYTES - 1] = 0x98;

    assert(dotr_card_service_ready());
    test_commit_and_interruption();
    test_media_failures();
    test_foreign_package();

    assert(dotr_vms_write(1, first, NULL) == 0);
    retire(VMUFS_REQUEST_COMPLETE, 0, 0, true);
    assert(dotr_card_service_end() && !dotr_vms_writing());
    assert(dotr_vms_exists(1) == -1);
    assert(dotr_card_service_ready());
    expect_record(1, first);
    expect_record(0, second);
    assert(dotr_card_service_end());
    puts("VMU save bridge: package, admission and retirement controls passed");
}
