/* DotRDC's /cd transport. Physical wave DMA uses the open ISO extent,
 * never a sector number from the original game. */
#include <dc/fs_iso9660.h>
#include <dc/cdrom.h>
#include <dc/gdrom_direct.h>
#include <dc/sound/sound.h>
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
        {"MENU","ENABLE"}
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

/* The main thread alternates SzFile and direct VRAM transfers from the
 * same archives. Never lend one seek cursor to two outstanding requests. */
static struct asset_file {
    const char *path;
    int fd, borrowed;
} archives[] = {
    {"DATA/MODEL.AFS", -1, 0},
    {"DATA/MONSTER.AFS", -1, 0},
    {"DATA/ACTORS.BIN", -1, 0},
    {"DATA/BOARDVQ.BIN", -1, 0},
    {"DATA/PICTURE.VQ", -1, 0}
};

int dotr_asset_open(const char *relative) {
    for(size_t i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        struct asset_file *a = &archives[i];
        if(a->borrowed || strcmp(relative, a->path)) continue;
        if(a->fd < 0)
            a->fd = dotr_disc_open(relative);
        a->borrowed = a->fd >= 0;
        return a->fd;
    }
    return dotr_disc_open(relative);
}

void dotr_asset_release(int fd, int success) {
    for(size_t i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        struct asset_file *a = &archives[i];
        if(a->fd != fd) continue;
        a->borrowed = 0;
        if(success) return;
        a->fd = -1;
        break;
    }
    fs_close(fd);
}

void dotr_asset_shutdown(void) {
    for(size_t i = 0; i < sizeof(archives)/sizeof(*archives); ++i) {
        struct asset_file *a = &archives[i];
        if(a->fd >= 0 && !a->borrowed) {
            fs_close(a->fd);
            a->fd = -1;
        }
    }
}

int dotr_disc_load_wave(int fd,unsigned file_bytes,unsigned offset,unsigned bytes,unsigned *out) {
    iso9660_file_info_t f,after;
    gdrom_direct_probe_result_t probe;
    if(!out || !bytes || ((offset|bytes|file_bytes)&2047u) || offset>file_bytes ||
       bytes>file_bytes-offset || fs_iso9660_get_backend()!=FS_ISO9660_BACKEND_DIRECT ||
       fs_iso9660_get_file_info(fd,&f)<0 || f.size!=file_bytes ||
       f.sector_count!=file_bytes/2048u || !f.extent_lba ||
       (uint64_t)f.extent_lba+150!=f.extent_fad ||
       (uint64_t)f.extent_fad+f.sector_count-1>UINT32_MAX ||
       (f.flags&(ISO9660_FILE_DIRECTORY|ISO9660_FILE_MULTI_EXTENT)) ||
       f.ext_attr_length || f.file_unit_size || f.interleave_gap) return 0;
    if(gdrom_direct_probe(&probe,500)<0 || !probe.status_valid || probe.result!=ERR_OK) return 0;
    gdrom_direct_sector_type_t mode=probe.status.disc_type==CD_CDROM_XA ||
        probe.status.disc_type==CD_CDI ? GDROM_DIRECT_SECTOR_MODE2_FORM1 : GDROM_DIRECT_SECTOR_MODE1;
    uint32_t base;
    if(gdrom_direct_load_aica(&base,f.extent_fad+offset/2048u,bytes/2048u,mode,500,NULL)<0)
        return 0;
    if(fs_iso9660_get_file_info(fd,&after)<0 || after.extent_fad!=f.extent_fad ||
       after.size!=f.size || after.flags!=f.flags || after.sector_count!=f.sector_count ||
       after.ext_attr_length || after.file_unit_size || after.interleave_gap) {
        snd_mem_free(base); return 0;
    }
    *out=base;
    return 1;
}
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
