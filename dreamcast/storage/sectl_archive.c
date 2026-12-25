#include "dreamcast/sectl_archive.h"
#include "dreamcast/file_disc.h"
#include <kosdec/afs.h>
#include <string.h>
#ifdef DOTR_TEST_ASSET_HASHES
#include "sha256.h"
#endif
#include "sectl_afs.generated.h"

const unsigned dotr_sectl_file_bytes = SECTL_FILE_BYTES;

#ifndef DOTR_TEST_ASSET_HASHES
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
#else
static _Alignas(32) unsigned char directory[SECTL_DIRECTORY_BYTES];
static struct kosdec_afs archive;

/* Only the immutable AFS directory is resident. Cue payloads stay on disc. */
static ptrdiff_t read_directory(void *ctx, uint64_t pos, void *out, size_t bytes) {
    (void)ctx;
    if (pos > sizeof(directory) || bytes > sizeof(directory) - (size_t)pos)
        return -1;
    memcpy(out, directory + (size_t)pos, bytes);
    return (ptrdiff_t)bytes;
}

#ifdef DOTR_TEST_ASSET_HASHES
static int matches(const void *data, unsigned bytes, const unsigned char *expected) {
    dotr_ram_sha256_t ctx;
    unsigned char digest[32];
    dotr_ram_sha256_init(&ctx);
    dotr_ram_sha256_update(&ctx, data, bytes);
    dotr_ram_sha256_final(&ctx, digest);
    return memcmp(digest, expected, sizeof(digest)) == 0;
}
#endif

int dotr_sectl_mount(void) {
    archive = (struct kosdec_afs){0};
    struct kosdec_afs candidate;
    if (!dotr_disc_read_prefix(dotr_sectl_path, SECTL_FILE_BYTES, directory, sizeof(directory)) ||
#ifdef DOTR_TEST_ASSET_HASHES
        !matches(directory, sizeof(directory), sectl_directory_digest) ||
#endif
        kosdec_afs_open(&candidate, read_directory, NULL, SECTL_FILE_BYTES) != KOSDEC_AFS_OK ||
        candidate.count != SECTL_CARDS || candidate.names_offset)
        return 0;
    archive = candidate;
    return 1;
}

int dotr_sectl_member(unsigned card, unsigned *offset, unsigned *bytes) {
    struct kosdec_afs_member m;
    if (!offset || !bytes || kosdec_afs_get(&archive, card, &m) != KOSDEC_AFS_OK ||
        m.offset < sizeof(directory) || m.offset % SECTL_RECORD_BYTES ||
        m.bytes != SECTL_RECORD_BYTES)
        return 0;
    *offset = m.offset;
    *bytes = m.bytes;
    return 1;
}

#endif

int dotr_sectl_verify(unsigned card, const void *data, unsigned offset, unsigned bytes) {
    unsigned start, length;
    if(!data || !dotr_sectl_member(card, &start, &length) ||
       offset != start || bytes != length)
        return 0;
#ifdef DOTR_TEST_ASSET_HASHES
    return matches(data, bytes, sectl_digest[sectl_digest_id[card]]);
#else
    return 1;
#endif
}
