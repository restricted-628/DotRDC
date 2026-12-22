#ifndef DOTR_TITLE_LEGACY_H
#define DOTR_TITLE_LEGACY_H

/* The native title owner calls this on entry after the last legacy frame
 * using TEXETC reaches COMPLETE. Run set-15 cleanup with no TEXETC read.
 * EAGAIN leaves the registry intact until pending category-9 producers
 * finish. The ordinary title and ending loaders remain callable. */
int dotr_text_prepare_native_title(void);

#endif
