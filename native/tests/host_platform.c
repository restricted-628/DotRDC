#include "resident.h"
#include "campaign_map.h"
#include "campaign_flow.h"
#include "practice.h"
#include "tutorial.h"
int campaign_save_selftest(void);
static unsigned turn_sounds,draw_sounds;
static unsigned card_sounds[128];
unsigned test_turn_sound_count(void) {return turn_sounds;}
unsigned test_draw_sound_count(void) {return draw_sounds;}
unsigned test_card_sound_count(unsigned id) {return card_sounds[id];}
void platform_sound(int bank,int id) {
    if(bank==0&&id==29)++turn_sounds;
    if(bank==0&&id==7)++draw_sounds;
    if(bank==1&&(unsigned)id<128)++card_sounds[id];
}
static unsigned music_requests,stonehenge_starts;
unsigned test_music_requests(void) {return music_requests;}
unsigned test_stonehenge_starts(void) {return stonehenge_starts;}
void platform_music(int id,int play) {
    ++music_requests;
    if(id==25&&play)++stonehenge_starts;
}
bool platform_music_busy(void) {return false;}
void platform_title(void) {}
void platform_poll_audio(void) {}
static unsigned last_fade;
unsigned test_fade_alpha(void) {return last_fade;}
void platform_draw(void) {last_fade=0;}
void platform_loading(unsigned counter,unsigned alpha,unsigned text_alpha) {(void)counter;(void)alpha;(void)text_alpha;}
void platform_flip(void) {campaign_map_frame_submitted(campaign_map_frame_token());if(practice_state()->active)tutorial_frame_submitted(tutorial_frame_token());}
void platform_event(const char *event, int value) { (void)event; (void)value; }
void platform_fade(const u8 color[4]) {last_fade=color[3];}
int main(void) { return dotr_selftest() || campaign_map_selftest() || campaign_flow_selftest() || practice_selftest() || duel_core_selftest() || tutorial_selftest() || campaign_save_selftest(); }
