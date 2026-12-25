/* Run against the authenticated private archive, not an embedded cue table. */
#include "dreamcast/sectl_archive.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static FILE *file;
static unsigned mounts, mode;
int dotr_disc_read_prefix(const char *name, unsigned total, void *buffer, unsigned bytes) {
    ++mounts;
    assert(strcmp(name, "SOUND/CARD/SECTL.AFS") == 0 && bytes == 8192);
    assert(fseek(file, 0, SEEK_END) == 0 && ftell(file) == (long)total);
    rewind(file);
    if (mode == 1) return 0;
    assert(fread(buffer, 1, bytes, file) == bytes);
    if (mode == 2) ((unsigned char *)buffer)[8] ^= 1;
    return 1;
}

static unsigned le32(const unsigned char *p) {
    return p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24;
}

int main(int argc, char **argv) {
    unsigned offset, bytes;
    assert(argc == 2 && (file = fopen(argv[1], "rb")));
    assert(!dotr_sectl_member(0, &offset, &bytes) && dotr_sectl_mount());
    for (unsigned card = 0; card < 1000; ++card) {
        unsigned char row[8], payload[2048];
        assert(fseek(file, 8 + 8 * card, SEEK_SET) == 0 && fread(row, 1, 8, file) == 8);
        assert(dotr_sectl_member(card, &offset, &bytes));
        assert(offset == le32(row) && bytes == le32(row + 4) && bytes == sizeof(payload));
        assert(fseek(file, offset, SEEK_SET) == 0 && fread(payload, 1, bytes, file) == bytes);
        assert(dotr_sectl_verify(card, payload, offset, bytes));
        assert(!dotr_sectl_verify(card, payload, offset + 2048, bytes));
        assert(!dotr_sectl_verify(card, payload, offset, bytes - 1));
#ifdef DOTR_TEST_ASSET_HASHES
        payload[17] ^= 1;
        assert(!dotr_sectl_verify(card, payload, offset, bytes));
#endif
    }
#ifdef DOTR_TEST_ASSET_HASHES
    assert(!dotr_sectl_member(1000, &offset, &bytes) && mounts == 1);
    for (mode = 1; mode <= 2; ++mode) {
        assert(!dotr_sectl_mount() && !dotr_sectl_member(621, &offset, &bytes));
    }
    mode = 0;
    assert(dotr_sectl_mount() && dotr_sectl_member(621, &offset, &bytes));
    puts("SECTL: 1000 ordinals and digest/corruption controls passed");
#else
    assert(!dotr_sectl_member(1000, &offset, &bytes) && !mounts);
    puts("SECTL: 1000 fixed ordinals matched libAFS layout without directory reads");
#endif
    fclose(file);
    return 0;
}
