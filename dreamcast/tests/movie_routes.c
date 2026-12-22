/* Link the real szgame.c entry points; only the platform owners are modeled. */
#include "common.h"
#include "dreamcast/movie.h"
#include <errno.h>

static int file, sound, starts, stops, logs, error_slot;
static enum dotr_movie_id expected;
static int expected_skip;
static volatile unsigned checks, failures;
static void check(int ok) { ++checks; failures += !ok; }
int *__errno(void) { return &error_slot; }
int printf(const char *fmt, ...) { (void)fmt; ++logs; return 0; }
int dotr_file_movie_enter(void) { check(!file && !sound); ++file; ++starts; return 0; }
void dotr_file_movie_leave(void) { check(file && !sound); --file; ++stops; }
int dotr_sound_movie_enter(void) { check(file && !sound); ++sound; return 0; }
void dotr_sound_movie_leave(void) { check(file && sound); --sound; }
int dotr_movie_play_id(enum dotr_movie_id id, int audio, int skip, bool indexed) {
    check(file && sound && id==expected && audio==1 && skip==expected_skip && indexed);
    return 0;
}
__attribute__((noinline)) int movie_routes_result(void) { return failures != 0; }
int main(void) {
    expected = DOTR_MOVIE_OPENING;
    expected_skip = 1;
    SzGame_PlayMovieNo(0,1,1);
    SzGame_PlayMovieNo(1,1,1);
    expected_skip = 0;
    expected = DOTR_MOVIE_ENDING_A;
    SzGame_PlayMovieNo(2,1,0);
    check(SzGame_PlayMovie((u8 *)"MOVIE/EDMV_A5.AVI",1,0)==0);
    expected = DOTR_MOVIE_ENDING_C;
    SzGame_PlayMovieNo(3,1,0);
    check(SzGame_PlayMovie((u8 *)"EDMV_C5.AVI",1,0)==0);
    check(!logs && starts==6 && stops==6 && !file && !sound);
    SzGame_PlayMovieNo(-1,1,0);
    SzGame_PlayMovieNo(4,1,0);
    check(logs==2 && errno==EINVAL);
    check(SzGame_PlayMovie(NULL,1,0)<0 && errno==EINVAL);
    check(SzGame_PlayMovie((u8 *)"UNKNOWN.PSS",1,0)<0 && errno==EINVAL);
    check(SzGame_PlayMovie((u8 *)"OPMV_US.PSS",1,1)<0 && errno==EINVAL);
    check(SzGame_PlayMovie((u8 *)"EDMV_A5.PSS",1,0)<0 && errno==EINVAL);
    check(SzGame_PlayMovie((u8 *)"EDMV_C5.PSS",1,0)<0 && errno==EINVAL);
    check(SzGame_PlayMovie((u8 *)"OPMV_320.SFD",1,1)<0 && errno==EINVAL);
    check(starts==6 && stops==6);
    return movie_routes_result();
}
