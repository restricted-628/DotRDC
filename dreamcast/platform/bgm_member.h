#ifndef DOTR_BGM_MEMBER_H
#define DOTR_BGM_MEMBER_H
#include <errno.h>
#include <kosdec/acx.h>
#include <kosdec/adx.h>

/* The native decoder admits its own header, including long v4 extensions.
 * Do not inspect codec fields or run a second, game-specific header parser. */
static inline int dotr_bgm_member_info(const struct kosdec_acx_member *member,
                                       struct kosdec_adx_info *info) {
    struct kosdec_adx_decoder decoder;
    uint8_t block[KOSDEC_ADX_HEADER_BUDGET];
    kosdec_adx_init(&decoder);
    for (uint32_t pos = 0; pos < member->bytes;) {
        size_t got;
        if (kosdec_acx_read(member, pos, block, sizeof(block), &got) != KOSDEC_ACX_OK || !got)
            return -EIO;
        struct kosdec_adx_result r = kosdec_adx_decode(&decoder, block, got, NULL, 0, false);
        if (kosdec_adx_get_info(&decoder, info) == KOSDEC_ADX_DONE) return 0;
        if (r.status == KOSDEC_ADX_UNSUPPORTED) return -ENOTSUP;
        if ((r.status != KOSDEC_ADX_MORE && r.status != KOSDEC_ADX_NEED_INPUT) ||
            !r.consumed || r.consumed > got) return -EBADMSG;
        pos += r.consumed;
    }
    return -EBADMSG;
}
#endif
