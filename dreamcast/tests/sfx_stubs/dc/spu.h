#include <stddef.h>
#include <stdint.h>
typedef struct spu_transfer_request spu_transfer_request_t;
typedef enum { SPU_TRANSFER_AUTO, SPU_TRANSFER_PIO, SPU_TRANSFER_DMA } spu_transfer_method_t;
typedef enum { SPU_TRANSFER_QUEUED,SPU_TRANSFER_RUNNING,SPU_TRANSFER_COMPLETE,
               SPU_TRANSFER_CANCELLED,SPU_TRANSFER_TIMED_OUT,SPU_TRANSFER_ERROR } spu_transfer_state_t;
typedef struct { spu_transfer_state_t state; int result,callback_pending; size_t requested_bytes,completed_bytes; } spu_transfer_status_t;
int spu_memload_async(uintptr_t,const void*,size_t,spu_transfer_method_t,uint32_t,
                      void (*)(spu_transfer_request_t*,const spu_transfer_status_t*,void*),
                      void*,spu_transfer_request_t**);
int spu_transfer_get_status(const spu_transfer_request_t*,spu_transfer_status_t*);
int spu_transfer_destroy(spu_transfer_request_t*);
