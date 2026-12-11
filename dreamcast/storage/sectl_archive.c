#include "dreamcast/sectl_archive.h"
#include "dreamcast/file_disc.h"
#include <kosdec/afs.h>
#include <string.h>
#include "sha256.h"
#include "sectl_afs.generated.h"

static _Alignas(32) unsigned char directory[SECTL_DIRECTORY_BYTES];
static struct kosdec_afs archive;
const unsigned dotr_sectl_file_bytes = SECTL_FILE_BYTES;

/* Only the immutable AFS directory is resident. Cue payloads stay on disc. */
static ptrdiff_t read_directory(void *ctx, uint64_t pos, void *out, size_t bytes) {
    (void)ctx;
    if (pos > sizeof(directory) || bytes > sizeof(directory) - (size_t)pos)
        return -1;
    memcpy(out, directory + (size_t)pos, bytes);
    return (ptrdiff_t)bytes;
}

static int matches(const void *data, unsigned bytes, const unsigned char *expected) {
    ovl_sha256_t ctx;
    unsigned char digest[32];
    ovl_sha256_init(&ctx);
    ovl_sha256_update(&ctx, data, bytes);
    ovl_sha256_final(&ctx, digest);
    return memcmp(digest, expected, sizeof(digest)) == 0;
}

int dotr_sectl_mount(void) {
    archive = (struct kosdec_afs){0};
    struct kosdec_afs candidate;
    if (!dotr_disc_read_prefix(dotr_sectl_path, SECTL_FILE_BYTES, directory, sizeof(directory)) ||
        !matches(directory, sizeof(directory), sectl_directory_digest) ||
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

int dotr_sectl_verify(unsigned card, const void *data, unsigned offset, unsigned bytes) {
    unsigned start, length;
    return data && dotr_sectl_member(card, &start, &length) &&
        offset == start && bytes == length && matches(data, bytes, sectl_digest[sectl_digest_id[card]]);
}
