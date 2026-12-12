#ifndef DOTR_RH2_SPAN_H
#define DOTR_RH2_SPAN_H

/* RhText_BindAddress writes base +0x0c and converts +4 in each 48-byte
 * descriptor. Validate the entire pack before rewriting a single offset. */
static inline u32 rh2_size(const u32 *h,u32 left) {
    if (!h || ((u32)h & 3) || left<0x60 || h[0]!=0x324852 || h[3]) return 0;
    u32 size=h[2], table=h[4], count=h[0x58/4];
    if (size<0x60 || size>left || (size&15) || table<0x60 || (table&3) ||
        table>size || count>(size-table)/48) return 0;
    const u32 *p=h+table/4;
    for (u32 i=0;i<count;i++,p+=12)
        if (p[1]>=size) return 0;
    return size;
}

#endif
