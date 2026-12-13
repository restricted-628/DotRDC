#ifndef DOTR_VIEWER_ENTRY_H
#define DOTR_VIEWER_ENTRY_H

/* Game-side API. A non-null host lends its projection scratch and a way
 * back to the paused deck. No I/O or model mutation on selection. */
struct dotr_viewer_host;
enum { DOTR_VIEWER_PACKET_LIMIT = 1024 * 1024, DOTR_VIEWER_TA_BYTES = DOTR_VIEWER_PACKET_LIMIT + 4096 };
struct dotr_viewer_host *dotr_viewer_deck_host(void);
int dotr_viewer_enter(struct dotr_viewer_host *host, unsigned xax);
int dotr_viewer_poll(void);
int dotr_viewer_leave(void);
int dotr_viewer_restore(struct dotr_viewer_host *host);
/* A refusal leaves the current selection, sound bank and mode intact. */
int dotr_game_push_viewer(int card);

#endif
