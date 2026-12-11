/* DotRDC's /cd transport. Original LBAs are translated by szfile before
 * reaching this boundary. This file only ever submits a file-backed read. */
#include <dc/fs_iso9660.h>
#include <dc/cdrom.h>
#include <kos/fs.h>
#include <arch/timer.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include "dreamcast/file_disc.h"

/* The remaining game file/config readers still use these switches. The
 * native movie player owns its paths; do not export a Sony device name. */
int dotr_game_start_environment(void) {
    static const char *const defaults[][2] = {
        {"HOME","."}, {"DBDIR","."}, {"SDDIR","."},
        {"MENU","ENABLE"}, {"PACKALL","ENABLE"}, {"CDVD","ENABLE"}
    };
    for (size_t i=0;i<sizeof(defaults)/sizeof(defaults[0]);++i)
        if (setenv(defaults[i][0],defaults[i][1],1)<0) return -1;
    return 0;
}

unsigned char *dotr_disc_env(const char *key) {
    if (!key) return NULL;
    return (unsigned char *)getenv(key);
}

int dotr_disc_mounted(void) {
    file_t d = fs_open("/cd", O_RDONLY | O_DIR);
    if (d == FILEHND_INVALID) return 0;
    fs_close(d);
    return 1;
}

int dotr_disc_open(const char *name) {
    char path[256] = "/cd/";
    size_t n = 4;
    if (!name) return -1;
    if (!strncmp(name, "cdrom0:", 7)) name += 7;
    while (*name == '/' || *name == '\\' ||
           (name[0] == '.' && (name[1] == '/' || name[1] == '\\')))
        name += name[0] == '.' ? 2 : 1;
    for (; *name; ++name) {
        if (name[0] == ';' && name[1] == '1' && !name[2]) break;
        if (n+1 >= sizeof(path) || *name == ':' ||
            (path[n-1] == '/' && name[0] == '.' && name[1] == '.' &&
             (!name[2] || name[2] == '/' || name[2] == '\\'))) return -1;
        path[n++] = *name == '\\' ? '/' : *name;
    }
    if (n == 4) return -1;
    path[n] = 0;
    return fs_open(path,O_RDONLY);
}

/* Independent metadata lookup: do not pump gameplay or invoke a queued
 * completion while the sound state machine is asking this question. */
int dotr_sound_file_exists(const char *name) {
    char path[256];
    if (!name || !*name) return 0;
    const char *dir = getenv("SDDIR");
    if (!dir) dir = ".";
    size_t d = strlen(dir), n = strlen(name);
    if (d >= sizeof(path) - 1 || n >= sizeof(path) - 1 - d) return 0;
    memcpy(path, dir, d);
    path[d] = '/';
    memcpy(path + d + 1, name, n + 1);
    int fd = dotr_disc_open(path);
    return fd >= 0 && fs_close(fd) == 0;
}

int dotr_disc_size(int fd) { return fs_total(fd); }
static int direct_range(unsigned offset, const void *dst, unsigned bytes) {
    return bytes && dst && !((offset | bytes) & 2047u) && !((uintptr_t)dst & 31u);
}

int dotr_disc_read_prefix(const char *name, unsigned file_bytes, void *dst, unsigned bytes) {
    if (!dst || !bytes || bytes > file_bytes || file_bytes > INT32_MAX) return 0;
    int fd = dotr_disc_open(name);
    if (fd < 0) return 0;
    unsigned got = 0;
    if (fs_total(fd) == file_bytes) {
        if (direct_range(0, dst, bytes)) {
            /* A short/failed direct read cannot authenticate this directory.
             * Never retry it through the byte path. */
            if (fs_iso9660_read_direct(fd, dst, bytes / 2048u) == (ssize_t)bytes)
                got = bytes;
        } else while (got < bytes) {
            ssize_t n = fs_read(fd, (unsigned char *)dst + got, bytes - got);
            if (n <= 0 || (size_t)n > bytes - got) break;
            got += (unsigned)n;
        }
    }
    return fs_close(fd) == 0 && got == bytes;
}
void dotr_disc_close(int fd) { fs_close(fd); }
unsigned dotr_disc_time_us(void) { return (unsigned)timer_us_gettime64(); }
void *dotr_disc_submit(int fd, unsigned offset, void *dst, unsigned bytes) {
    if (fs_seek(fd, offset, SEEK_SET) != (off_t)offset) return NULL;
    /* The queue supplies the logical length (clamped to EOF). Use the
     * strict sector API when the complete destination is DMA-ready. The
     * byte reader handles partial sectors without overwriting their tails. */
    if (direct_range(offset, dst, bytes))
        return fs_iso9660_read_direct_async(fd,dst,bytes/2048u,0,NULL,NULL);
    return fs_iso9660_read_async(fd,dst,bytes,0,NULL,NULL);
}

int dotr_disc_retire(void *request, unsigned expected) {
    cdrom_request_status_t s;
    if (cdrom_request_get_status(request,&s) < 0) return 0; /* ownership unknown */
    if (s.state == CDROM_REQUEST_QUEUED || s.state == CDROM_REQUEST_RUNNING) return 0;
    if (cdrom_request_destroy(request) < 0) return 0;
    return s.state == CDROM_REQUEST_COMPLETE && s.data_bytes == expected ? 1 : -1;
}

int dotr_disc_cancel(void *request) {
    return cdrom_request_cancel(request);
}
