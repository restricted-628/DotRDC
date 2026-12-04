#ifndef DOTR_STARTER_LEGACY_H
#define DOTR_STARTER_LEGACY_H

/* Use on a native starter-carousel campaign entry after the display owner
 * has retired the last legacy sampler. Run the original set-10 cleanup
 * without loading the complete portrait list. EAGAIN leaves all entries
 * intact while a relevant legacy file callback still owns them. */
int dotr_text_prepare_native_starter(void);

#endif
