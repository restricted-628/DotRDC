#include <lz4.h>

/* DLZ4 files contain the decoded size and 32 KiB independent raw blocks.
 * A block whose stored size equals its output size is stored verbatim. */
enum { MODEL_LZ4_BLOCK_BYTES = 32768 };

static bool practice_read_lz4(FILE *file, uint8_t *output, size_t bytes) {
    uint8_t header[8];
    if(fread(header,1,sizeof(header),file)!=sizeof(header)||memcmp(header,"DLZ4",4))return false;
    uint32_t decoded=(uint32_t)header[4]|(uint32_t)header[5]<<8|
        (uint32_t)header[6]<<16|(uint32_t)header[7]<<24;
    if(decoded!=bytes||!bytes)return false;
    char *scratch=memalign(32,MODEL_LZ4_BLOCK_BYTES);
    if(!scratch)return false;
    bool ok=false;
    while(bytes) {
        uint8_t block_header[2];
        if(fread(block_header,1,sizeof(block_header),file)!=sizeof(block_header))goto done;
        unsigned stored=block_header[0]|(unsigned)block_header[1]<<8;
        unsigned block=bytes<MODEL_LZ4_BLOCK_BYTES?bytes:MODEL_LZ4_BLOCK_BYTES;
        if(!stored||stored>block)goto done;
        bool raw=stored==block;
        if(fread(raw?(void *)output:(void *)scratch,1,stored,file)!=stored)goto done;
        if(!raw&&LZ4_decompress_safe(scratch,(char *)output,stored,block)!=(int)block)goto done;
        output+=block;
        bytes-=block;
        renderer_loading_checkpoint();
    }
    ok=fgetc(file)==EOF&&!ferror(file);
done:
    free(scratch);
    return ok;
}

static bool practice_read_asset(const char *path, void *output, size_t bytes, uint32_t crc) {
    FILE *file=fopen(path,"rb");
    if(!file)return false;
    size_t length=strlen(path);
    renderer_loading_begin();
    bool packed=length>=2&&strcmp(path+length-2,"L4")==0;
    bool ok=packed?practice_read_lz4(file,output,bytes):renderer_read(file,output,bytes);
    fclose(file);
    return ok&&crc32_ram(output,bytes)==crc;
}
