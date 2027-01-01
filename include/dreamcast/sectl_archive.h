#ifndef DOTR_SECTL_ARCHIVE_H
#define DOTR_SECTL_ARCHIVE_H
/* Mount before gameplay. The host checks payloads. Runtime lookups check ranges. */
int dotr_sectl_mount(void);
int dotr_sectl_member(unsigned card, unsigned *offset, unsigned *bytes);
int dotr_sectl_verify(unsigned card, const void *data, unsigned offset, unsigned bytes);
extern const char dotr_sectl_path[];
extern const unsigned dotr_sectl_file_bytes;
#endif
