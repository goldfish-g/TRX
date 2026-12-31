#include <trx/game/clock/common.h>

#include <SDL2/SDL_timer.h>
#include <emscripten.h>

// A game further behind than this, in seconds, goes on from where it is. The
// browser stopped the page, as a phone does while the player is in another
// app. Up to there the game makes up for all of the time, so that a slow
// device draws less and still keeps its pace. The most that one was behind was
// a second and a half, and more than a second when it saved.
#define M_MAX_LAG 2.0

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
    return (int32_t)(*lag / frame);
}
