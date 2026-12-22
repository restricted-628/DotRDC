#ifndef DOTR_CAMPAIGN_MAP_MODE_H
#define DOTR_CAMPAIGN_MAP_MODE_H

/* The original group 3/set 2 site, then ModeAct phase 3. Only an armed
 * map handles the request; unselected campaigns retain the normal merge. */
int dotr_campaign_map_request(void);
int dotr_campaign_map_poll(void);
/* Stage a group-3 replacement. The outer loop holds its pending draw,
 * without advancing any script clocks, until step returns zero. */
int dotr_campaign_map_select(unsigned set);
int dotr_campaign_map_step(void);
int dotr_map_route_enter(void);
int dotr_map_route_leave(void);
int dotr_map_route_active(void);
int dotr_map_entry_selected(int menu);
int dotr_map_departing(void);
/* The first map replaces the opening in mode 11, without a ModeInit. */
int dotr_game_campaign_step(void);
#endif
