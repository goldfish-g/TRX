// Lets the browser end the game's threads when their page goes, as it does
// when the player leaves with the browser's way back: then nobody tells the
// threads to stop.
//
// Safari before 27.3 cannot end a thread that sleeps without a time limit
// (https://bugs.webkit.org/show_bug.cgi?id=289686). The thread stays for good,
// and with it all of the game's memory and the compiled engine, even once the
// page is loaded anew. So none sleeps for long at once here. Whatever waits,
// in the C library, in SDL or in FFmpeg, does it with emscripten_futex_wait(),
// which the linker puts the function below in place of (src/meson.build).

#include <emscripten.h>
#include <emscripten/threading.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>

#define M_NAP_MS 1000.0

int __real_emscripten_futex_wait(
    volatile void *addr, uint32_t val, double max_wait_ms);
int __wrap_emscripten_futex_wait(
    volatile void *addr, uint32_t val, double max_wait_ms);

// Safari looks whether it should end the thread only in some places: never in
// WebAssembly, and only by chance in JavaScript it has compiled to machine
// code, but always in Atomics.wait(), which does not wait here.
// clang-format off
EM_JS(void, M_LetBrowserEndThread, (void), {
    globalThis.neverWaits ??= new Int32Array(new SharedArrayBuffer(4));
    Atomics.wait(globalThis.neverWaits, 0, 1, 0);
});
// clang-format on

int __wrap_emscripten_futex_wait(
    volatile void *const addr, const uint32_t val, const double max_wait_ms)
{
    // The page's own thread is not allowed to sleep, and ends with its page.
    if (emscripten_is_main_browser_thread()) {
        return __real_emscripten_futex_wait(addr, val, max_wait_ms);
    }
    const bool is_endless = max_wait_ms == INFINITY;
    while (true) {
        const int result = __real_emscripten_futex_wait(
            addr, val, is_endless ? M_NAP_MS : max_wait_ms);
        if (result != -ETIMEDOUT) {
            return result;
        }
        M_LetBrowserEndThread();
        if (!is_endless) {
            return result;
        }
    }
}
