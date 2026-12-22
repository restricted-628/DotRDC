#include "dreamcast/projected_xyz.h"
#include <assert.h>
#include <string.h>

int main(void) {
    for(unsigned offset = 0; offset < 8; ++offset) {
        uint8_t arena[16];
        memset(arena, 0xa5, sizeof(arena));
        dotr_store_projected_xyz(arena + offset, 0xfedc, 0x0123, 0xaa456789);
        const uint8_t packed[] = {0xdc, 0xfe, 0x23, 0x01, 0x89, 0x67, 0x45, 0xa5};
        assert(!memcmp(arena + offset, packed, sizeof(packed)));
        for(unsigned i = 0; i < sizeof(arena); ++i)
            if(i < offset || i >= offset + 8) assert(arena[i] == 0xa5);
    }
    return 0;
}
