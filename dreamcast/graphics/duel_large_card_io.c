#include "duel_large_card_io.h"

#include <errno.h>
#include <string.h>

#include "field_faces.inc"

int dotr_duel_large_card_role(const dotr_duel_card_material_t *material, bool campaign_backs) {
    if(!material || !material->large)
        return -EINVAL;

    unsigned role = material->skin;
    switch(material->face) {
        case DOTR_CARD_BLANK:
            role = 7;
            break;
        case DOTR_CARD_CONCEALED:
        case DOTR_CARD_BACK:
            if(role < 8 || role > 9)
                return -EINVAL;
            if(material->face == DOTR_CARD_BACK) {
                if(!campaign_backs)
                    return -ENOTSUP;
                role += 2;
            }
            break;
        case DOTR_CARD_FACE:
            if(role > 7)
                return -EINVAL;
            break;
        default:
            return -EINVAL;
    }

    return role;
}

int dotr_duel_field_face_begin(dotr_model_reader_t *reader, unsigned name,
                               void *window, dotr_model_verify_t verify, uint32_t *generation) {
    _Static_assert(sizeof(field_face_hash)/sizeof(*field_face_hash) == DOTR_FIELD_NAMES,
                   "one authenticated window per card name");
    const unsigned card = name - DOTR_FIELD_FIRST_NAME;
    if(card >= DOTR_FIELD_NAMES)
        return -EINVAL;
    dotr_model_extent_t extent = {
        .offset = (card * DOTR_FIELD_RECORD_BYTES) & ~(DOTR_MODEL_SECTOR_BYTES - 1u),
        .logical_bytes = DOTR_FIELD_READ, .stored_bytes = DOTR_FIELD_READ,
    };
#ifdef DOTR_TEST_ASSET_HASHES
    memcpy(extent.sha256, field_face_hash[card], sizeof(extent.sha256));
#endif
    return dotr_model_begin(reader, "UI/FLDFACE.BIN", DOTR_FIELD_NAMES * DOTR_FIELD_RECORD_BYTES,
                            &extent, window, DOTR_FIELD_READ, verify, generation);
}
