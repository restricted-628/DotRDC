#include "duel_large_card_io.h"

#include <errno.h>
#include <string.h>

#include "duel_large_card_ranges.inc"

static const char large_card_path[] = "UI/DUELLARG.PVR";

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

int dotr_duel_large_card_plan(const dotr_duel_card_material_t *material, bool campaign_backs,
                              dotr_duel_large_card_plan_t *out) {
    if(!out)
        return -EINVAL;
    const int role = dotr_duel_large_card_role(material, campaign_backs);
    if(role < 0)
        return role;

    const unsigned image = duel_large_card_roles[role];
    dotr_duel_large_card_plan_t plan = {
        .reads = {
            {.kind = DOTR_LARGE_CARD_PALETTE, .range = duel_large_card_palettes[image]},
            {.kind = DOTR_LARGE_CARD_SKIN, .range = duel_large_card_rows[image][0], .rows = 128},
            {.kind = DOTR_LARGE_CARD_SKIN, .range = duel_large_card_rows[image][1], .first_row = 128, .rows = 128},
            {.kind = DOTR_LARGE_CARD_SKIN, .range = duel_large_card_rows[image][2], .first_row = 256, .rows = 112},
        },
        .count = 4,
    };
    if(material->face == DOTR_CARD_FACE) {
        const unsigned name = (unsigned)material->name - DUEL_LARGE_CARD_FIRST_NAME;
        if(name >= sizeof(duel_large_card_names) / sizeof(*duel_large_card_names))
            return -EINVAL;
        plan.reads[plan.count++] = (dotr_duel_large_card_read_t){
            .kind = DOTR_LARGE_CARD_BADGES, .range = DUEL_LARGE_CARD_BADGE_RANGE,
        };
        if(material->show_stats) {
            plan.reads[plan.count++] = (dotr_duel_large_card_read_t){
                .kind = DOTR_LARGE_CARD_DIGITS, .range = DUEL_LARGE_CARD_DIGIT_RANGE,
            };
        }
        plan.reads[plan.count++] = (dotr_duel_large_card_read_t){
            .kind = DOTR_LARGE_CARD_NAME, .range = duel_large_card_names[name].range,
            .name_width = duel_large_card_names[name].width,
        };
    }
    *out = plan;
    return 0;
}

int dotr_duel_large_card_begin(dotr_model_reader_t *reader, const dotr_duel_large_card_plan_t *plan,
                               unsigned read, void *scratch, size_t capacity,
                               dotr_model_verify_t verify, uint32_t *generation) {
    if(!plan || read >= plan->count || read >= DOTR_LARGE_CARD_MAX_READS ||
       plan->reads[read].range >= sizeof(duel_large_card_ranges) / sizeof(*duel_large_card_ranges))
        return -EINVAL;
    const unsigned range = plan->reads[read].range;
    const uint32_t bytes = duel_large_card_ranges[range].bytes;
    dotr_model_extent_t extent = {
        .offset = duel_large_card_ranges[range].sector * DOTR_MODEL_SECTOR_BYTES,
        .logical_bytes = bytes,
        .stored_bytes = (bytes + DOTR_MODEL_SECTOR_BYTES - 1) & ~(DOTR_MODEL_SECTOR_BYTES - 1u),
    };
    memcpy(extent.sha256, duel_large_card_ranges[range].sha256, sizeof(extent.sha256));
    return dotr_model_begin(reader, large_card_path, DUEL_LARGE_CARD_FILE_BYTES, &extent,
                           scratch, capacity, verify, generation);
}
