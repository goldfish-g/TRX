#include <trx/game/clock/common.h>

#include <emscripten.h>

void Clock_Delay(const int32_t ms)
{
    // Asyncify leaves the game here and gives control back to the page, even
    // for a wait of zero. The game goes on from here afterwards.
    emscripten_sleep(ms > 0 ? ms : 0);
}
