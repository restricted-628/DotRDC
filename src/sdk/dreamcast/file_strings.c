/* Game imports of standard newlib operations. Do not use the EE FILE layout
 * or its global reentrancy record on KOS. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

int scePrintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap,fmt);
    int n = vprintf(fmt,ap);
    va_end(ap);
    return n;
}

/* 0x199b50 selects the current stdout, calls vfprintf, and keeps its result.
 * The movie library's alternate linker spelling denotes this same address. */
int func_00199B50(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vprintf(fmt, ap);
    va_end(ap);
    return n;
}
extern __typeof__(func_00199B50) func_00199B50_b __attribute__((alias("func_00199B50")));

void func_0019B0F8(int name,int value,int replace) {
    setenv((const char *)name,(const char *)value,replace);
}

int func_0019B648(char *dst, const char *fmt, ...) {
    va_list ap;
    va_start(ap,fmt);
    int n = vsprintf(dst,fmt,ap);
    va_end(ap);
    return n;
}
char *func_0019BDD8(char *dst,const char *s) { return strcpy(dst,s); }
int func_0019BEF0(const char *s) { return (int)strlen(s); }
char *func_0019C478(const char *s,int c) { return strrchr(s,c); }
/* Resident calls use the old spelling even when no module import header
 * is present. Use the native library, not the original MIPS leaf. */
void *func_00198948(void *dst,int c,unsigned bytes) { return memset(dst,c,bytes); }
void *func_00198790(void *dst,const void *src,int bytes) { return memcpy(dst,src,(size_t)bytes); }

int dotr_write_host_bmp(const char *dir,int *counter,const void *fileHeader,const void *info,
                        const unsigned short *pixels) {
    /* host0: is the development host, not /cd or the player's VMU.
       Use the dcload mount; capture is optional when no host is attached. */
    unsigned char buffer[0x780];
    FILE *file;
    int ok=0;
    if (!dir) goto done;
    while (*dir=='/') ++dir;
    for (;;) {
        if (*counter<0 || *counter==INT_MAX) goto done;
        int len=snprintf((char *)buffer,sizeof(buffer),"/pc/%s/frame%03d.bmp",dir,(*counter)++);
        if (len<0 || (unsigned)len>=sizeof(buffer)) goto done;
        file=fopen((char *)buffer,"rb");
        if (!file) { if (errno!=ENOENT) goto done; break; }
        fclose(file);
    }
    file=fopen((char *)buffer,"wb");
    if (file) {
        if (fwrite(fileHeader,1,14,file)!=14 || fwrite(info,1,40,file)!=40) goto close_file;
        for (int y=447;y>=0;y--) {
            for (int x=0;x<640;x++) {
                unsigned short p=pixels[y*640+x];
                buffer[3*x]=((p>>7)&0xf8)|((p>>12)&7);
                buffer[3*x+1]=((p>>2)&0xf8)|((p>>7)&7);
                buffer[3*x+2]=((p<<3)&0xf8)|((p>>2)&7);
            }
            if (fwrite(buffer,1,sizeof(buffer),file)!=sizeof(buffer)) goto close_file;
        }
        ok=1;
close_file:
        if (fclose(file)!=0) ok=0;
    }
done:
    return ok;
}
