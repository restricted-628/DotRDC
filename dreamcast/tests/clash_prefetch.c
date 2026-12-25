/* Real CMODULE bytes and libOVL; simulate only the drive, heap and P1 addresses. */
#include "../effects/shared_effect_window.c"
static volatile unsigned checks, failures, submits, closed, cancelled;
static int ready;
#define CHECK(c) do { ++checks; if(!(c)) ++failures; } while(0)
__asm__(".section .rodata.archive,\"a\"\n.balign 32\n_archive_start:\n"
        ".incbin \"" CLASH_FILE "\"\n.text");
extern const uint8_t archive_start[];
static _Alignas(32) unsigned char heap[128*1024];
static unsigned pos;
void *aligned_alloc(size_t align, size_t n) {
    CHECK(align==32 && n<=sizeof heap-pos);
    void *result=heap+pos;
    pos+=(n+31)&~31u;
    return result;
}
void *malloc(size_t n) { return aligned_alloc(32,n); }
void free(void *p) { (void)p; }
void abort(void) { __asm__ volatile("trapa #0xc3"); __builtin_unreachable(); }
int *__errno(void) { static int e; return &e; }
fs_iso9660_backend_t fs_iso9660_get_backend(void) { return FS_ISO9660_BACKEND_DIRECT; }
file_t fs_open(const char *path,int mode) {
    CHECK(!strcmp(path,"/cd/DATA/CMODULE.AFS") && mode==O_RDONLY);
    return 4;
}
int fs_close(file_t fd) { ++closed; return 0; }
ssize_t fs_total(file_t fd) { return dotr_overlay_afs_archives[0].bytes; }
int fs_fstat(file_t fd,struct stat *out) { CHECK(0); return -1; }
off_t fs_seek(file_t fd,off_t off,int whence) { CHECK(0); return -1; }
ssize_t fs_read(file_t fd,void *dst,size_t n) { CHECK(0); return -1; }
void *dotr_disc_submit(int fd,unsigned start,void *dst,unsigned n) {
    CHECK(fd==4 && start==catalogue(0,604)->offset && n==7*2048 && !((uintptr_t)dst&31u));
    memcpy(dst,archive_start+start,n);
    ++submits;
    return dst;
}
int dotr_disc_retire(void *req,unsigned n) {
    CHECK(req==clash.buffer && n==7*2048);
    return ready;
}
int dotr_disc_cancel(void *req) { ++cancelled; return 0; }

__attribute__((noinline)) int finished(void) { return failures!=0; }
int main(void) {
    CHECK(!dotr_shared_effect_mount());
    CHECK(dotr_shared_clash_step()==1 && dotr_shared_clash_step()==1 && submits==1);
    CHECK(dotr_shared_effect_close()==-EBUSY);
    CHECK(dotr_shared_clash_drain() && !closed && cancelled==1);
    ready=1;
    CHECK(!dotr_shared_clash_drain() && closed==1 && !used);
    CHECK(dotr_shared_clash_step()==1);
    clash.buffer[clash.split]^=1;
    CHECK(!dotr_shared_clash_step() && closed==2 && !installed);
    CHECK(!dotr_shared_effect_can_start(0,604) && dotr_shared_effect_can_start(0,605)==-EAGAIN);
    CHECK(!dotr_shared_effect_close());
    CHECK(dotr_shared_clash_step()==1 && !dotr_shared_clash_step());
    CHECK(!dotr_shared_clash_step() && submits==3 && closed==3);
    for(unsigned i=604;i<=605;++i) {
        const dotr_overlay_afs_member_t *row=catalogue(0,i);
        struct record *r=find(row);
        CHECK(r && !memcmp(r->bytes,archive_start+row->offset,
                           dco_project_members[row->member].expected.package_bytes));
        dotr_effect_image_t image;
        CHECK(!acquire(NULL,i,&image) && dotr_shared_effect_matches(&image,0,i));
        CHECK(dotr_shared_effect_close()==-EBUSY && !release(NULL,&image));
    }
    CHECK(!dotr_shared_effect_close() && !used && !installed);
    dotr_effect_range_t range;
    CHECK(!dotr_shared_effect_mount());
    CHECK(!dotr_shared_effect_range(0,500,&range));
    CHECK(!strcmp(range.path,"DATA/CMODULE.AFS") && !(range.bytes&2047u));
    const uint8_t *member=archive_start+range.offset;
    CHECK(dotr_shared_effect_publish(0,500,member,range.offset+2048,range.bytes)<0);
    CHECK(dotr_shared_effect_can_start(0,500)==-EAGAIN);
    CHECK(!dotr_shared_effect_publish(0,500,member,range.offset,range.bytes));
    CHECK(!dotr_shared_effect_can_start(0,500));
    CHECK(!dotr_shared_effect_close());
    return finished();
}
