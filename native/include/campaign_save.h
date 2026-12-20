#ifndef DOTR_CAMPAIGN_SAVE_H
#define DOTR_CAMPAIGN_SAVE_H
#include <stdbool.h>
typedef enum {
    CAMPAIGN_SAVE_IDLE, CAMPAIGN_SAVE_PENDING, CAMPAIGN_SAVE_OK,
    CAMPAIGN_SAVE_NO_VMU, CAMPAIGN_SAVE_NO_SPACE, CAMPAIGN_SAVE_NO_FILE,
    CAMPAIGN_SAVE_INVALID, CAMPAIGN_SAVE_IO_ERROR, CAMPAIGN_SAVE_CONFIRM
} campaign_save_status_t;
void campaign_save_enable(void);
campaign_save_status_t campaign_save_write(void);
campaign_save_status_t campaign_save_write_profile(void);
campaign_save_status_t campaign_save_read(void);
campaign_save_status_t campaign_save_load_status(void);
bool campaign_save_resume(void);
bool campaign_save_restore_profile(void);
const char *campaign_save_message(campaign_save_status_t status);
#endif
