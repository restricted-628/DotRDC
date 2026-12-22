/* Host: build with libADX/src/adx_setup.c and -I<libADX>/src.
 * A decoder update must keep the full-disc profile bit exact. */
#include <assert.h>
#include "adx_math.h"

#define media_adx_rounded_coefficients game_rounded
#define media_adx_coefficients game_general
#include "../platform/bgm_fixed_setup.inc"
#undef media_adx_coefficients
#undef media_adx_rounded_coefficients

int main(void) {
    int16_t sdk[2], game[2] = {0};
    assert(!media_adx_rounded_coefficients(24000, 500, sdk));
    assert(!game_rounded(24000, 500, game));
    assert(game[0] == sdk[0] && game[1] == sdk[1]);
    game[0] = game[1] = 42;
    assert(game_rounded(24000, 500, 0) == -1);
    assert(game_rounded(24000, 499, game) == -1);
    assert(game_rounded(44100, 500, game) == -1);
    assert(game_general(48000, 500, game) == -1);
    assert(game[0] == 42 && game[1] == 42);
    return 0;
}
