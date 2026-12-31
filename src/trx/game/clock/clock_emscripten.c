#include <trx/core/utils.h>
#include <trx/game/clock/common.h>

#include <SDL2/SDL_timer.h>
#include <emscripten.h>

// A game further behind than this, in seconds, goes on from where it is. The
// browser stopped the page, as a phone does while the player is in another
// app, or the device is too slow to ever catch up.
#define M_MAX_LAG 1.0

// How much time runs between two frames at most, in seconds. The rest waits
// for the next frames, so that a slow device still draws some.
#define M_MAX_CATCH_UP 0.1

// Sleeping hands control back to the page, even for no time at all, so that
// it can show the frame and deliver input. Asyncify then resumes the game
// where it slept.
void Clock_Delay(const int32_t ms)
{
    emscripten_sleep(ms > 0 ? ms : 0);
}

int32_t Clock_GetDueFrames(double *const lag, const double frame)
{
    const double second = SDL_GetPerformanceFrequency();
    if (*lag > M_MAX_LAG * second + frame) {
        *lag = frame;
    }
    const int32_t due = *lag / frame;
    const int32_t most = M_MAX_CATCH_UP * second / frame + 0.5;
    return MIN(due, MAX(most, 1));
}
