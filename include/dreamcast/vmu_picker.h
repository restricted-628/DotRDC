#ifndef DOTR_DREAMCAST_VMU_PICKER_H
#define DOTR_DREAMCAST_VMU_PICKER_H

#include <stdint.h>

enum {
    DOTR_VMU_PICKER_MAX_CARDS = 20, /* Four ports, five subunits per port. */
    DOTR_VMU_PICKER_SAVE_SLOTS = 3,
    DOTR_VMU_PICKER_MAX_ROWS = DOTR_VMU_PICKER_SAVE_SLOTS + 1,
    DOTR_VMU_PICKER_FILENAME_LEN = 13,
    DOTR_VMU_PICKER_NO_CARD = UINT8_MAX,
};

/* The UI returns a key together with the revision of the view that supplied
 * it. Zero means there is no action for this row. */
typedef uint32_t dotr_vmu_picker_key_t;

enum dotr_vmu_picker_mode {
    DOTR_VMU_PICKER_LOAD,
    DOTR_VMU_PICKER_SAVE,
};

enum dotr_vmu_picker_card_status {
    DOTR_VMU_CARD_CHECKING,
    DOTR_VMU_CARD_READY,
    DOTR_VMU_CARD_DEGRADED,
    DOTR_VMU_CARD_UNFORMATTED,
    DOTR_VMU_CARD_CORRUPT,
    DOTR_VMU_CARD_UNSUPPORTED,
    DOTR_VMU_CARD_IO_ERROR,
};

enum dotr_vmu_picker_row_kind {
    DOTR_VMU_ROW_FILE,
    DOTR_VMU_ROW_NEW_SAVE,
};

enum dotr_vmu_picker_row_status {
    DOTR_VMU_ROW_CHECKING,
    DOTR_VMU_ROW_EMPTY,       /* Vacant slot. Nonzero key permits creation in SAVE. */
    DOTR_VMU_ROW_CANDIDATE,   /* Occupied name. Confirm to verify its data. */
    DOTR_VMU_ROW_READY,       /* Verified file or an admitted New Save target. */
    DOTR_VMU_ROW_FOREIGN,
    DOTR_VMU_ROW_CORRUPT,
    DOTR_VMU_ROW_UNSUPPORTED,
    DOTR_VMU_ROW_IO_ERROR,
    DOTR_VMU_ROW_NO_SPACE,    /* Insufficient blocks or directory entries. */
    DOTR_VMU_ROW_NO_SLOT,     /* All three reserved filenames are occupied. */
    DOTR_VMU_ROW_UNAVAILABLE, /* The selected card cannot supply this row. */
};

struct dotr_vmu_picker_card {
    dotr_vmu_picker_key_t key;
    enum dotr_vmu_picker_card_status status;
    /* Capacity fields are meaningful for READY and DEGRADED cards. */
    uint16_t free_blocks;
    uint16_t free_directory_entries;
    uint8_t port; /* 0 = A through 3 = D. */
    uint8_t unit; /* Physical subunit 1 through 5. */
};

struct dotr_vmu_picker_stamp {
    uint16_t year; /* Zero when unavailable. Remaining fields are decimal. */
    uint8_t month, day, hour, minute;
};

struct dotr_vmu_picker_row {
    dotr_vmu_picker_key_t key;
    enum dotr_vmu_picker_row_kind kind;
    enum dotr_vmu_picker_row_status status;
    struct dotr_vmu_picker_stamp stamp;
    uint16_t blocks; /* Allocated on disk, or needed for New Save. */
    uint8_t slot;    /* 1 to 3, or zero if New Save has no candidate. */
    char filename[DOTR_VMU_PICKER_FILENAME_LEN]; /* NUL-terminated. */
};

/* A copied, read-only view. Cards are ordered by port then unit. For the
 * selected card, rows 0 through 2 are DOTR-SAVE, DOTR-SAVE-02 and
 * DOTR-SAVE-03. Row 3 is internal in SAVE mode and describes New Save.
 * With no selected card, selected_card is NO_CARD and row_count is zero.
 * Attachment, bank, file validation and request state are backend-owned. */
struct dotr_vmu_picker_view {
    uint32_t revision;
    enum dotr_vmu_picker_mode mode;
    uint8_t card_count;
    uint8_t selected_card;
    uint8_t row_count;
    struct dotr_vmu_picker_card cards[DOTR_VMU_PICKER_MAX_CARDS];
    struct dotr_vmu_picker_row rows[DOTR_VMU_PICKER_MAX_ROWS];
};

#endif
