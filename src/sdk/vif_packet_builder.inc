/* Starts VIF1 packet `pkt` in buffer `buf`. */
void sceVif1PkInit(s32 *pkt, s32 buf) {
    pkt[1] = buf;
    pkt[0] = buf;
    pkt[2] = 0;
}

/* Closes VIF1 packet `pkt`; returns its end. */
s32 sceVif1PkTerminate(void *pkt) {
    s32 *temp_a2;
    s32 var_a1;

    var_a1 = (*(s32 *)pkt);
    temp_a2 = (*(s32 **)((u8 *)pkt + 8));
    if (var_a1 & 0xC) {
        do {
            *(s32 *)var_a1 = 0;
            var_a1 += 4;
        } while (var_a1 & 0xC);
    }
    if (temp_a2 != NULL) {
        s32 n = (((__int128 *)var_a1) - ((__int128 *)temp_a2)) - 1; *temp_a2 += n;
    }
    (*(s32 *)pkt) = var_a1;
    (*(s32 **)((u8 *)pkt + 8)) = NULL;
    return var_a1;
}

/* Adds a DMA "cnt" tag to VIF1 packet `pkt`. */
void sceVif1PkCnt(void *pkt, s32 arg1) {
    u32 *tag;
    s32 ret;

    ret = sceVif1PkTerminate(pkt);
    tag = *(u32 **)pkt;
    *(u32 **)((u8 *)pkt + 8) = (u32 *)ret;
    *tag++ = arg1 | 0x10000000;
    *(s32 *)((u8 *)pkt + 0xC) = 0;
    *(u32 **)pkt = tag + 1;
    tag[0] = 0;
}

/* Opens GIF tag `tag` in VIF1 packet `pkt`. */
void sceVif1PkOpenGifTag(void *pkt, __int128 tag) {
    __int128 *temp_v0;

    temp_v0 = (*(__int128 **)pkt);
    *temp_v0 = tag;
    (*(__int128 **)((u8 *)pkt + 0x14)) = temp_v0;
    (*(__int128 **)pkt) = (__int128 *) (temp_v0 + 1);
}

/* Closes the open GIF tag of VIF1 packet `pkt`. */
void sceVif1PkCloseGifTag(void *pkt) {
    u64 *code = *(u64 **)((u8 *)pkt + 0x14);
    s32 cur = *(s32 *)pkt;
    u64 v = *code;
    u32 n = ((cur - (s32)code) >> 3) - 2;
    u64 mode = (v >> 58) & 3;
    u32 d;
    s32 p;

    if (mode != 1) {
        n >>= 1;
    }
    if (mode != 2) {
        d = v >> 60;
        if (d == 0) {
            d = 16;
        }
        n = (n + d - 1) / d;
    }
    *(s32 *)((u8 *)pkt + 0x14) = 0;
    *code = v + n;
    p = cur;
    if (p & 0xC) {
        do {
            *(s32 *)p = 0;
            p += 4;
        } while (p & 0xC);
    }
    *(s32 *)pkt = p;
}

/* libvifpk's sceVif1Packet */
struct sceVif1Packet {
    u32 *pCurrent;
    u32 *pBase;
    u32 *pDmaTag;
    u32 *pVifCode;
    u32 numlen;
    u32 pad;
};

#define pPacket ((struct sceVif1Packet *)pkt)

/* Pads VIF1 packet `pkt` to a `bit` boundary at `pos`. */
void sceVif1PkAlign(void *pkt, s32 bit, s32 pos)
{
    u32 ma;
    u32 end;

    ma = 0xffffffff >> (32 - ((bit + 2) & 0x1f));
    end = ((u32)pPacket->pCurrent & ~ma) + pos * 4;
    if (end < (u32)pPacket->pCurrent) {
        end = end + (ma + 1);
    }
    while ((u32)pPacket->pCurrent < end) {
        *pPacket->pCurrent++ = 0;
    }
}

#undef pPacket

/* Adds VIF code `code` to packet `pkt`. */
void sceVif1PkAddCode(s32 **pkt, s32 code) {
    *(*pkt)++ = code;
}

/* Adds data word `data` to packet `pkt`. */
void sceVif1PkAddData(s32 **pkt, s32 data) {
    *(*pkt)++ = data;
}

/* Adds GS register write `addr` = `data` to VIF1 packet `pkt`. */
void sceVif1PkAddGsAD(void *pkt, s32 addr, s64 data) {
    u32 *tag;

    tag = *(u32 **)pkt;
    *tag++ = (s32)data;
    tag[0] = data >> 32;
    *(u32 **)pkt = tag + 3;
    tag[1] = addr;
    tag[2] = 0;
}

/* Opens a DIRECTHL block in VIF1 packet `pkt` (`irq`). */
void sceVif1PkOpenDirectHLCode(void *pkt, s32 irq) {
    s32 *temp_a1;

    sceVif1PkAlign(pkt, 2, 3);
    temp_a1 = (*(s32 **)pkt);
    (*(s32 **)((u8 *)pkt + 0xC)) = temp_a1;
    (*(s32 **)pkt) = (s32 *) (temp_a1 + 1);
    *temp_a1 = (irq != 0) ? 0xD1000000 : 0x51000000;
}

/* Closes the open DIRECTHL block of VIF1 packet `pkt`. */
void sceVif1PkCloseDirectHLCode(void *pkt) {
    u32 *tag;
    u32 *end;

    tag = *(u32 **)((u8 *)pkt + 0xC);
    *(u32 **)((u8 *)pkt + 0xC) = NULL;
    end = *(u32 **)pkt - 1;
    *tag += (u32)(end - tag) >> 2;
}
