#ifndef DOTR_BLOCK_WORKERS_H
#define DOTR_BLOCK_WORKERS_H

#include <kos/lz4_block_service.h>

/* Actor motion restoration: track cursors plus a tile of four lanes. */
enum { DOTR_BLOCK_SCRATCH = (1024 + 4 * 512) * sizeof(uint32_t) };

/* Main owner only. A successful submit borrows the job and its buffers
 * through a terminal lz4_block_poll, including on scene cancellation. */
int dotr_block_submit(lz4_block_direction_t direction, lz4_block_job_t *job);

#endif
