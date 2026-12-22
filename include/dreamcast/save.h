#ifndef DOTR_DC_SAVE_H
#define DOTR_DC_SAVE_H
#include <stddef.h>
#include <stdint.h>

/* One selected profile, not both RAM slots: 4 header, 0xffa0 profile,
 * 0x14c campaign bytes. Preserve even fields that are not named yet. */
#define DOTR_SAVE_BYTES 0x100f0u
#define DOTR_SAVE_MAX (DOTR_SAVE_BYTES + 5u)
/* Nonoverlapping input/output. NULL output measures the exact payload.
 * Decode only into scratch until the outer VMS CRC and game checksum pass. */
size_t dotr_save_encode(const uint8_t *record,uint8_t *out,size_t capacity);
int dotr_save_decode(const uint8_t *src,size_t length,uint8_t *record);
/* Validate a payload and compare its decoded bytes without a scratch record. */
int dotr_save_matches(const uint8_t *src,size_t length,const uint8_t *record);
/* One VMS file on the selected controller's first VMU. Caller serializes
 * ordinary save/load menu operations. The old record is the one presented
 * for overwrite confirmation, or NULL for exclusive creation. */
/* Poll A1/B1 once per menu tick. No output pointers survive a call.
 * Capacity is checked against the encoded file by dotr_vms_fits. */
typedef enum {
    DOTR_VMS_PENDING, DOTR_VMS_ABSENT, DOTR_VMS_UNFORMATTED,
    DOTR_VMS_READY, DOTR_VMS_ERROR
} dotr_vms_status_t;
dotr_vms_status_t dotr_vms_probe(int port);
/* Invalidate a previous job's result without freeing its in-flight storage. */
void dotr_vms_probe_reset(void);
int dotr_vms_exists(int port);
int dotr_vms_load(int port,uint8_t *scratch);
unsigned dotr_vms_blocks(const uint8_t *record);
int dotr_vms_fits(int port,const uint8_t *record);
int dotr_vms_write(int port,const uint8_t *record,const uint8_t *old);
int dotr_vms_writing(void);
int dotr_vms_finish(int wait);
#endif
