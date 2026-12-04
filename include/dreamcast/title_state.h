#ifndef DOTR_TITLE_STATE_H
#define DOTR_TITLE_STATE_H

#include <stddef.h>

#define DOTR_TITLE_STATE_FILE "MODEL/TITLESTA.BIN"
#define DOTR_TITLE_STATE_BYTES 28672

/* 0 after the verified merge has bound both rose slots, -EAGAIN while its
 * request is pending, or a terminal negative errno. Pump SzFile to progress. */
int dotr_title_state_status(void);
int dotr_title_state_matches(const void *data, size_t bytes);

#endif
