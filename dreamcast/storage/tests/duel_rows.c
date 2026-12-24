/* Native PICTURE.VQ: scattered hands and browse windows share one arena. */
#include "gallery_window.h"
#include <assert.h>
#include <errno.h>
#include <string.h>

static dotr_gallery_cache_t cache;
static uint32_t crc[DOTR_GALLERY_ROWS];

int main(void) {
    for(unsigned i=0; i<DOTR_GALLERY_ROWS; ++i) crc[i]=0x1dceb87a;
    assert(!dotr_gallery_init_duel(&cache,DOTR_GALLERY_FILE_BYTES,crc,DOTR_GALLERY_ROWS));
    dotr_gallery_fetch_t f;
    dotr_gallery_row_t held[16], next;
    for(unsigned i=0; i<16; ++i) {
        unsigned id=i*50;
        assert(!dotr_gallery_prepare(&cache,id,&f));
        assert(f.bytes==18432 && f.offset==id*18432 && !((uintptr_t)f.destination&31));
        memset(f.destination,0,f.bytes);
        assert(!dotr_gallery_finish(&cache,f.ticket,f.bytes));
        assert(!dotr_gallery_acquire(&cache,id,&held[i]));
        for(unsigned j=0; j<i; ++j) assert(held[j].data!=held[i].data);
    }
    assert(dotr_gallery_close(&cache)==-EBUSY);
    assert(dotr_gallery_prepare(&cache,870,&f)==-EBUSY);
    assert(!dotr_gallery_release(&cache,held[11].ticket));
    assert(!dotr_gallery_prepare(&cache,870,&f) && f.destination==held[11].data);
    assert(dotr_gallery_finish(&cache,f.ticket,f.bytes-1)==-EIO);
    assert(dotr_gallery_acquire(&cache,870,&next)==-EAGAIN);
    assert(!dotr_gallery_prepare(&cache,870,&f));
    memset(f.destination,1,f.bytes);
    assert(!dotr_gallery_finish(&cache,f.ticket,f.bytes));
    assert(dotr_gallery_acquire(&cache,870,&next)==-EBADMSG);
    for(unsigned i=0; i<16; ++i) if(i!=11) {
        assert(!held[i].data[0]);
        assert(!dotr_gallery_release(&cache,held[i].ticket));
    }
    assert(!dotr_gallery_close(&cache));
    assert(!dotr_gallery_init_native_queued(&cache,DOTR_GALLERY_FILE_BYTES,crc,DOTR_GALLERY_ROWS));
    assert(!dotr_gallery_prepare(&cache,3,&f) && !f.offset && f.bytes==8*18432);
    assert(!dotr_gallery_finish(&cache,f.ticket,f.bytes));
    assert(!dotr_gallery_prepare(&cache,870,&f) && f.offset==864*18432 && f.bytes==7*18432);
    assert(!dotr_gallery_finish(&cache,f.ticket,f.bytes));
    assert(!dotr_gallery_close(&cache));
}
