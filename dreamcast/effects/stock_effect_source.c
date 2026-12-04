#include "stock_effect_source.h"
#include "dreamcast/effect_dco_call.h"
#ifdef DOTR_DCO_STOCK_PILOT
#include "pilot_call.h"
#endif

#include <errno.h>
#include <limits.h>
#include <stddef.h>

static int sdk_error(void) {
    return -(errno ? errno : EIO);
}

/* First typed ABI: group 0. B/M will use their own audited dispatch surface,
 * not an invented compatibility call through the campaign work signature. */
static int acquire_member(void *context, uint32_t card, dotr_effect_image_t *image) {
    dotr_stock_effect_source_t *source = context;
    if (!source || !source->pool || !image) return -EINVAL;
    if (source->held_slot) return -EBUSY;
    const dotr_overlay_afs_member_t *row = dotr_overlay_afs_find(0, card);
    if (!row) return -ENOENT;
    const dotr_overlay_afs_archive_t *archive = &dotr_overlay_afs_archives[0];
    const dco_project_member_t *member = &dco_project_members[row->member];
    if (dco_project_profiles[member->slot] != 1) return -ENOTSUP;

    dotr_stock_effect_slot_t *place = &source->pool->slots[member->slot];
    if (!place->slot &&
        ovl_slot_create(&dco_project_slots[member->slot], &place->slot) < 0)
        return sdk_error();
    if (place->loans == UINT_MAX) return -EOVERFLOW;
    if (place->admitted != row) {
        if (place->loans) return -EBUSY;
        /* A failed replacement can preserve the old image or retire it.
         * Don't reuse a remembered image unless this owner loaded it. */
        place->admitted = NULL;
        ovl_load_result_t result;
        if (ovl_load_range(place->slot, archive->path, archive->bytes, row->offset,
                           &member->expected, &result) < 0)
            return sdk_error();
        if (!result.image_admitted) return -EIO;
        place->admitted = row;
    }
    if (ovl_acquire(place->slot, &source->token, &source->view) < 0)
        return sdk_error();

    ++place->loans;
    source->held_slot = place;
    source->card = card;
    *image = (dotr_effect_image_t){source, source->view.generation};
    return 0;
}

static int release_member(void *context, const dotr_effect_image_t *image) {
    dotr_stock_effect_source_t *source = context;
    if (!source || !image || image->loan != source || !source->held_slot ||
        image->generation != source->view.generation)
        return -ESTALE;
    if (ovl_release(source->held_slot->slot, &source->token) < 0)
        return sdk_error();
    --source->held_slot->loans;
    source->held_slot = NULL;
    return 0;
}

void dotr_stock_effect_source_init(dotr_stock_effect_source_t *source,
                                   dotr_stock_effect_pool_t *pool) {
    *source = (dotr_stock_effect_source_t){
        .provider = {acquire_member, release_member, source},
        .pool = pool
    };
}

int dotr_stock_effect_call(void *work, const dotr_effect_image_t *image,
                           void *context, int32_t *game_result) {
    if (!work || !image || !context || !game_result) return -EINVAL;
    const dotr_stock_effect_source_t *source = image->loan;
    if (!source || !source->held_slot || image->generation != source->view.generation)
        return -ESTALE;
    dotr_effect_dco_call_t call = {
        .abi = DOTR_EFFECT_DCO_ABI, .card = source->card, .work = work,
        .work_bytes = DOTR_EFFECT_DCO_WORK_BYTES, .mode = *(const int32_t *)context
    };
#ifdef DOTR_DCO_STOCK_PILOT
    dotr_effect_pilot_call_t pilot = {.call = call,
        .services = dotr_effect_pilot_services(source->card)};
    if (!pilot.services) return -ENOTSUP;
    pilot.call.abi = DOTR_DCO_PILOT_ABI;
    int status = source->view.entry(&pilot);
    if (!status) *game_result = pilot.call.game_result;
#else
    int status = source->view.entry(&call);
    if (!status) *game_result = call.game_result;
#endif
    return status;
}

int dotr_stock_effect_pool_close(dotr_stock_effect_pool_t *pool) {
    if (!pool) return -EINVAL;
    for (size_t i = 0; i < DCO_SLOT_COUNT; ++i) {
        dotr_stock_effect_slot_t *place = &pool->slots[i];
        if (!place->slot) continue;
        if (ovl_unload(place->slot) < 0) return sdk_error();
        place->admitted = NULL;
        if (ovl_slot_destroy(place->slot) < 0) return sdk_error();
        place->slot = NULL;
    }
    return 0;
}
