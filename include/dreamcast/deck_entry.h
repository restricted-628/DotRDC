#ifndef DOTR_DECK_ENTRY_H
#define DOTR_DECK_ENTRY_H

/* Game thread, at the black mode boundary. Repeat only -EAGAIN. */
struct dotr_viewer_host;
int dotr_deck_enter(void);
/* Map Edit shares the window/palette owner, poll and leave with Deck Edit. */
int dotr_editor_enter(void);
int dotr_custom_enter(void);
int dotr_trade_enter(void);
int dotr_slot_enter(void);
int dotr_deck_leave(void);
#ifdef DOTR_SCENE_BANKS
/* Scope the optional ready-window handoff to a single black mode switch. */
void dotr_menu_windows_begin_switch(int from, int to);
void dotr_menu_windows_end_switch(void);
#endif
int dotr_deck_poll(void);
int dotr_deck_open_viewer(struct dotr_viewer_host *parent,unsigned xax);

#endif
