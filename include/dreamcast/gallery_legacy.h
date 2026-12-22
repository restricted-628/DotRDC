#ifndef DOTR_GALLERY_LEGACY_H
#define DOTR_GALLERY_LEGACY_H

/* The game/display owner calls this at the gallery cutover after its last
 * legacy picture reader has retired. Pending set-0 file callbacks return
 * -EAGAIN before any legacy gallery entries are removed. Other packs and
 * loose category-1 images keep their existing ownership. */
int dotr_text_retire_legacy_gallery(void);

/* Enter a native deck or trade mode once the display owner has selected it.
 * Prepare the original model/unit context and retire the old gallery without
 * queueing the nine pack reads or the two player portraits. The ordinary
 * set-0 loader remains available for legacy modes. The display owner tracks
 * completed mode preparation. */
int dotr_text_prepare_native_gallery(void);

/* Practice already owns the models and units. Retire just the old duel
 * pictures/portraits and conflicting packs, or wait for their callbacks. */
int dotr_text_prepare_native_practice(void);

#endif
