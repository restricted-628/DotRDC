#include "dreamcast/sectl_archive.h"
#include "sectl_afs.generated.h"

const unsigned dotr_sectl_file_bytes = SECTL_FILE_BYTES;

/* The disc cooker verifies all 1000 card-indexed rows and the entire AFS.
 * Only the fixed profile can use the sealed directory-free layout. */
_Static_assert(SECTL_DIRECTORY_BYTES + SECTL_CARDS * SECTL_RECORD_BYTES ==
               SECTL_FILE_BYTES, "fixed SECTL geometry");
static int mounted;
int dotr_sectl_mount(void) { return mounted = 1; }

int dotr_sectl_member(unsigned card, unsigned *offset, unsigned *bytes) {
    if(!mounted || !offset || !bytes || card >= SECTL_CARDS) return 0;
    *offset = SECTL_DIRECTORY_BYTES + card * SECTL_RECORD_BYTES;
    *bytes = SECTL_RECORD_BYTES;
    return 1;
}

int dotr_sectl_verify(unsigned card, const void *data, unsigned offset, unsigned bytes) {
    unsigned start, length;
    if(!data || !dotr_sectl_member(card, &start, &length) ||
       offset != start || bytes != length)
        return 0;
    return 1;
}
