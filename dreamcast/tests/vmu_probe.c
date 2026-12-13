/* SH-4: real card service, controlled Maple attachments and VMUFS retirement. */
#include <dc/maple.h>
#include <dc/vmufs.h>
#include <kos/fs.h>
#include <stdlib.h>
#include "dreamcast/save.h"
#include "dreamcast/scanout.h"

extern int dotr_card_service_end(void);
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }
static maple_device_t card[2];
static vmufs_volume_info_t *output;
static vmufs_request_status_t status;
static int busy, submissions, refused;
static int token;
#define REQUEST ((vmufs_request_t *)(void *)&token)

file_t fs_open(const char *name, int mode) { (void)name; (void)mode; return 1; }
int fs_close(file_t fd) { return fd != 1; }
void free(void *p) { check(!p); }
int printf(const char *fmt, ...) { (void)fmt; check(0); return -1; }
maple_device_t *maple_enum_dev(int port, int unit) {
    check((unsigned)port < 2 && unit == 1);
    return &card[port];
}
vmufs_request_t *vmufs_get_volume_info_async(maple_device_t *dev,
        vmufs_volume_info_t *out, vmufs_request_callback_t cb, void *arg) {
    check(!output && !cb && !arg && dev->info.functions == MAPLE_FUNC_MEMCARD);
    if(refused) return NULL;
    ++submissions;
    output = out;
    status = (vmufs_request_status_t){.state=VMUFS_REQUEST_QUEUED};
    return REQUEST;
}
int vmufs_request_get_status(const vmufs_request_t *req, vmufs_request_status_t *out) {
    check(req == REQUEST && output);
    *out = status;
    return 0;
}
int vmufs_request_wait(vmufs_request_t *req, uint32_t timeout, vmufs_request_status_t *out) {
    check(!timeout);
    return vmufs_request_get_status(req, out);
}
int vmufs_request_destroy(vmufs_request_t *req) {
    check(req == REQUEST && output && status.state == VMUFS_REQUEST_COMPLETE);
    if(busy) return -1;
    output = NULL;
    return 0;
}
__attribute__((noinline)) int probe_result(void) { return failures != 0; }
int main(void) {
    check(dotr_vms_probe(0) == DOTR_VMS_ERROR);
    check(dotr_card_service_ready());
    check(dotr_vms_probe(2) == DOTR_VMS_ERROR);
    check(dotr_vms_probe(0) == DOTR_VMS_ABSENT && !submissions);
    card[0].info.functions = card[1].info.functions = MAPLE_FUNC_MEMCARD;
    refused = 1;
    check(dotr_vms_probe(0) == DOTR_VMS_ERROR);
    refused = 0;
    check(dotr_vms_probe(0) == DOTR_VMS_PENDING);
    dotr_vms_probe_reset();
    status.state = VMUFS_REQUEST_COMPLETE;
    output->state = VMUFS_VOLUME_READY;
    check(dotr_vms_probe(0) == DOTR_VMS_PENDING && !output);
    check(dotr_vms_probe(0) == DOTR_VMS_PENDING);
    status.state = VMUFS_REQUEST_RUNNING;
    check(dotr_vms_probe(1) == DOTR_VMS_PENDING && submissions == 2);
    output->state = VMUFS_VOLUME_READY;
    status.state = VMUFS_REQUEST_COMPLETE;
    busy = 1;
    check(dotr_vms_probe(1) == DOTR_VMS_PENDING && output);
    busy = 0;
    check(dotr_vms_probe(1) == DOTR_VMS_PENDING && !output);
    check(dotr_vms_probe(1) == DOTR_VMS_PENDING && submissions == 3);
    status.state = VMUFS_REQUEST_COMPLETE;
    output->state = VMUFS_VOLUME_UNFORMATTED;
    check(dotr_vms_probe(1) == DOTR_VMS_UNFORMATTED);
    check(dotr_vms_probe(0) == DOTR_VMS_PENDING);
    status.state = VMUFS_REQUEST_COMPLETE;
    output->state = VMUFS_VOLUME_DEGRADED;
    check(dotr_vms_probe(0) == DOTR_VMS_READY);
    check(dotr_vms_probe(0) == DOTR_VMS_PENDING);
    status.state = VMUFS_REQUEST_COMPLETE;
    output->state = VMUFS_VOLUME_CORRUPT;
    check(dotr_vms_probe(0) == DOTR_VMS_ERROR);
    check(dotr_vms_probe(1) == DOTR_VMS_PENDING);
    check(!dotr_card_service_end() && output);
    status.state = VMUFS_REQUEST_COMPLETE;
    check(dotr_card_service_end() && !output);
    return probe_result();
}
