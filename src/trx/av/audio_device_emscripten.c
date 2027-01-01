// SDL has the browser fetch its sound on the page's own thread, the one that
// draws, so that every slow frame can be heard. Here a thread of the game's
// own mixes a little ahead into a ring, and the browser's sound thread plays
// from there.

#include <trx/av/audio_internal.h>
#include <trx/core/log.h>
#include <trx/core/utils.h>

#include <SDL2/SDL_mutex.h>
#include <SDL2/SDL_timer.h>
#include <emscripten.h>
#include <emscripten/console.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

// SDL counts its own devices from 2.
#define M_DEVICE_ID 1

#define M_STEP_BYTES                                                           \
    (AUDIO_SAMPLES * AUDIO_WORKING_CHANNELS * (int32_t)sizeof(float))
#define M_STEP_MS (AUDIO_SAMPLES * 1000.0 / AUDIO_WORKING_RATE)

// A power of two, so that the counters may run over.
#define M_RING_FRAMES 16384

// How much sound is ready at first, how much more after each gap in it, and
// how much at most.
#define M_READY_MS 20
#define M_MORE_MS 10
#define M_MOST_MS 200

// How far the sound may get ahead of the time, and how much faster it may go
// from there on. After a stay in another app a browser asks at once for sound
// that it missed, up to all of that time, and a film, which keeps time by it,
// would jump ahead by as much.
#define M_AHEAD_MS 300.0
#define M_AHEAD_SPEED 1.1
#define M_STAY_MS 500.0
#define M_REST_MS 5

// How often the mixer looks after a player that takes nothing, and when it
// goes on without it.
#define M_LOOK_MS 40
#define M_STALL_MS 240

// The numbers in front of the sound in the ring. The counters are of frames
// and only ever grow.
typedef enum {
    M_RING_PLAYED = 0,
    M_RING_MIXED = 1,
    M_RING_GAPS = 2,
    // Whether the player has nothing to play right now.
    M_RING_IS_DRY = 3,
    // How many frames the player may take at once.
    M_RING_LEAST = 4,
} M_RING_NUMBER;

static SDL_AudioSpec m_Spec;
static SDL_AudioStream *m_Resampler = nullptr;
static int32_t m_Rate = 0;
static SDL_mutex *m_Mutex = nullptr;
static pthread_t m_Thread;
static bool m_HasThread = false;
static atomic_bool m_ShouldStop = false;

// The ring is shared memory of its own, outside that of the game. Safari keeps
// the sound thread of a page that is gone, and with it everything that thread
// was given: with the game's memory in its hands, each game played would leave
// all of it behind (https://bugs.webkit.org/show_bug.cgi?id=256023).
//
// The mixer's thread makes the ring, as nothing can be handed to it once it
// runs, and sends it to the page for the player.
// clang-format off
EM_JS(void, M_OpenRing, (int32_t ring_frames), {
    const shared = new SharedArrayBuffer(32 + ring_frames * 8);
    globalThis.soundRing = [new Int32Array(shared, 0, 8), new Float32Array(shared, 32)];
    postMessage({ soundRing: shared });
});

EM_JS(void, M_CloseRing, (void), {
    delete globalThis.soundRing;
});

EM_JS(int32_t, M_ReadRing, (M_RING_NUMBER number), {
    return Atomics.load(globalThis.soundRing[0], number);
});

// Waits until the player has taken more than that, or for so long. Returns
// whether it has.
EM_JS(bool, M_WaitForPlayer, (int32_t played, int32_t wait_ms), {
    return Atomics.wait(globalThis.soundRing[0], 0, played, wait_ms) !== 'timed-out';
});

EM_JS(void, M_FillRing, (const float *from, int32_t count), {
    const [control, frames] = globalThis.soundRing;
    const mixed = Atomics.load(control, 1);
    const at = (mixed * 2) & (frames.length - 1);
    const source = new Float32Array(wasmMemory.buffer, from, count * 2);
    const fits = Math.min(source.length, frames.length - at);
    frames.set(source.subarray(0, fits), at);
    frames.set(source.subarray(fits), 0);
    Atomics.store(control, 1, (mixed + count) | 0);
});

// Starts the player and returns the rate it plays at, or 0 without one.
EM_JS(int32_t, M_StartPlayer, (void), {
    const Context = globalThis.AudioContext ?? globalThis.webkitAudioContext;
    if (Context === undefined) {
        return 0;
    }

    const take = (control, frames, left, right) => {
        const played = Atomics.load(control, 0);
        const mixed = Atomics.load(control, 1);
        const count = Math.min((mixed - played) | 0, left.length);
        const last = frames.length / 2 - 1;
        for (let i = 0; i < count; i++) {
            const at = ((played + i) & last) * 2;
            left[i] = frames[at];
            right[i] = frames[at + 1];
        }
        left.fill(0, count);
        right.fill(0, count);
        const isDry = count < left.length;
        if (isDry && control[3] === 0 && mixed !== 0) {
            Atomics.add(control, 2, 1);
        }
        control[3] = isDry ? 1 : 0;
        Atomics.store(control, 0, played + count);
        // More often than the mixer makes a step.
        if (((played ^ (played + count)) & ~255) !== 0 || isDry) {
            Atomics.notify(control, 0);
        }
    };

    const views = (ring) => [new Int32Array(ring, 0, 8), new Float32Array(ring, 32)];
    let context;
    try {
        context = new Context();
    } catch {
        return 0;
    }
    const player = { context, node: null };
    const ringSent = new Promise((resolve) => { player.takeRing = resolve; });
    Module['sound'] = player;

    const playFromWorklet = async () => {
        const source = `
            const take = ${take};
            const views = ${views};
            registerProcessor('trx-player', class extends AudioWorkletProcessor {
                constructor({ processorOptions: { ring } }) {
                    super();
                    this.views = views(ring);
                    this.isOpen = true;
                    this.port.onmessage = () => { this.isOpen = false; };
                }
                process(inputs, [[left, right = left]]) {
                    if (this.isOpen) {
                        take(...this.views, left, right);
                    }
                    return this.isOpen;
                }
            });`;
        const url = URL.createObjectURL(new Blob([source], { type: 'text/javascript' }));
        try {
            await context.audioWorklet.addModule(url);
        } finally {
            URL.revokeObjectURL(url);
        }
        const ring = await ringSent;
        if (player.node !== null || context.state === 'closed') {
            return;
        }
        player.node = new AudioWorkletNode(context, 'trx-player', {
            numberOfInputs: 0,
            outputChannelCount: [2],
            processorOptions: { ring },
        });
        player.node.onprocessorerror = () => {
            player.node.disconnect();
            player.node = null;
            playFromPage('the worklet failed');
        };
        player.node.connect(context.destination);
    };

    // As SDL does it, for a browser that has no worklet, or where it does not
    // start or fails.
    const playFromPage = async (reason) => {
        const [control, frames] = views(await ringSent);
        if (player.node !== null || context.state === 'closed') {
            return;
        }
        console.warn("The page's own thread plays the sound: " + reason);
        const length = 2048;
        Atomics.store(control, 4, length);
        player.node = context.createScriptProcessor(length, 0, 2);
        player.node.onaudioprocess = ({ outputBuffer }) =>
            take(control, frames, outputBuffer.getChannelData(0), outputBuffer.getChannelData(1));
        player.node.connect(context.destination);
    };

    playFromWorklet().catch(playFromPage);
    player.timer = setTimeout(() => playFromPage('the worklet did not start'), 5000);

    // A browser may allow sound only once the player has pressed something, and
    // takes it away for a phone call without giving it back.
    player.wake = () => {
        const mayPlay = navigator.userActivation?.hasBeenActive ?? true;
        if (context.state !== 'running' && context.state !== 'closed' && mayPlay && !document.hidden) {
            context.resume().catch(() => {});
        }
    };
    player.events = ['pointerup', 'touchend', 'keydown', 'visibilitychange'];
    player.events.forEach((name) => document.addEventListener(name, player.wake, true));
    player.poll = setInterval(player.wake, 250);
    return context.sampleRate;
});

// Waits on the page for the ring that the mixer's thread sends.
EM_JS(void, M_TakeRing, (pthread_t thread), {
    const player = Module['sound'];
    const worker = PThread.pthreads[thread];
    const onMessage = ({ data }) => {
        if (data.soundRing !== undefined) {
            worker.removeEventListener('message', onMessage);
            player.takeRing(data.soundRing);
        }
    };
    worker.addEventListener('message', onMessage);
});

EM_JS(void, M_StopPlayer, (void), {
    const player = Module['sound'];
    if (player === undefined) {
        return;
    }
    delete Module['sound'];
    clearTimeout(player.timer);
    clearInterval(player.poll);
    player.events.forEach((name) => document.removeEventListener(name, player.wake, true));
    if (player.node !== null) {
        player.node.port?.postMessage(null);
        player.node.onaudioprocess = null;
        player.node.disconnect();
    }
    player.context.close().catch(() => {});
});
// clang-format on

static void M_MixStep(const bool is_heard)
{
    float step[AUDIO_SAMPLES * AUDIO_WORKING_CHANNELS];
    SDL_LockMutex(m_Mutex);
    m_Spec.callback(m_Spec.userdata, (Uint8 *)step, M_STEP_BYTES);
    SDL_UnlockMutex(m_Mutex);

    if (!is_heard || SDL_AudioStreamPut(m_Resampler, step, M_STEP_BYTES) != 0) {
        return;
    }
    while (true) {
        const int32_t got = SDL_AudioStreamGet(m_Resampler, step, sizeof(step));
        if (got <= 0) {
            break;
        }
        M_FillRing(step, got / (AUDIO_WORKING_CHANNELS * sizeof(float)));
    }
}

static void *M_Thread(void *const user_data)
{
    M_OpenRing(M_RING_FRAMES);
    int32_t ready_ms = M_READY_MS;
    int32_t gaps = 0;
    int32_t stalled_ms = 0;
    double allowed_ms = M_AHEAD_MS;
    double last_ms = emscripten_get_now();
    while (!atomic_load(&m_ShouldStop)) {
        const double now_ms = emscripten_get_now();
        allowed_ms += (now_ms - last_ms) * M_AHEAD_SPEED;
        CLAMPG(allowed_ms, M_AHEAD_MS);
        if (now_ms - last_ms > M_STAY_MS) {
            allowed_ms = M_AHEAD_MS / 3.0;
        }
        last_ms = now_ms;

        // Silence because the player is ahead is no reason to have more ready.
        if (allowed_ms < M_AHEAD_MS / 2.0) {
            gaps = M_ReadRing(M_RING_GAPS);
        } else if (gaps != M_ReadRing(M_RING_GAPS)) {
            if (gaps == 0) {
                emscripten_console_log(
                    "The sound had a gap: from now on more of it is ready.");
            }
            gaps = M_ReadRing(M_RING_GAPS);
            ready_ms = MIN(ready_ms + M_MORE_MS, M_MOST_MS);
        }

        const int32_t played = M_ReadRing(M_RING_PLAYED);
        const int32_t ready = M_ReadRing(M_RING_MIXED) - played;
        const int32_t wanted =
            m_Rate / 1000 * ready_ms + M_ReadRing(M_RING_LEAST);
        if (ready < MIN(wanted, M_RING_FRAMES * 3 / 4)) {
            if (allowed_ms < M_STEP_MS) {
                SDL_Delay(M_REST_MS);
                continue;
            }
            allowed_ms -= M_STEP_MS;
            M_MixStep(true);
            stalled_ms = 0;
            continue;
        }
        if (M_WaitForPlayer(played, M_LOOK_MS)) {
            continue;
        }
        // Music and films keep time by the sound, which has to go on while the
        // browser does not allow any.
        stalled_ms += M_LOOK_MS;
        if (stalled_ms >= M_STALL_MS) {
            const int32_t frames = AUDIO_WORKING_RATE * M_LOOK_MS / 1000;
            for (int32_t i = 0; i < frames; i += AUDIO_SAMPLES) {
                M_MixStep(false);
            }
        }
    }
    M_CloseRing();
    return nullptr;
}

SDL_AudioDeviceID Audio_Device_Open(const SDL_AudioSpec *const spec)
{
    m_Spec = *spec;
    m_Rate = M_StartPlayer();
    if (m_Rate == 0) {
        SDL_SetError("the browser plays no sound");
        return 0;
    }
    m_Resampler = SDL_NewAudioStream(
        spec->format, spec->channels, spec->freq, AUDIO_F32,
        AUDIO_WORKING_CHANNELS, m_Rate);
    m_Mutex = SDL_CreateMutex();
    LOG_INFO("The sound plays at %d Hz", m_Rate);
    return M_DEVICE_ID;
}

void Audio_Device_Start(const SDL_AudioDeviceID id)
{
    atomic_store(&m_ShouldStop, false);
    const int error = pthread_create(&m_Thread, nullptr, M_Thread, nullptr);
    if (error != 0) {
        LOG_ERROR("Failed to start the audio mixer: %s", strerror(error));
        return;
    }
    m_HasThread = true;
    M_TakeRing(m_Thread);
}

void Audio_Device_Stop(const SDL_AudioDeviceID id)
{
    if (m_HasThread) {
        atomic_store(&m_ShouldStop, true);
        pthread_join(m_Thread, nullptr);
        m_HasThread = false;
    }
    M_StopPlayer();
}

void Audio_Device_Close(const SDL_AudioDeviceID id)
{
    SDL_DestroyMutex(m_Mutex);
    m_Mutex = nullptr;
    SDL_FreeAudioStream(m_Resampler);
    m_Resampler = nullptr;
}

void Audio_Device_Lock(const SDL_AudioDeviceID id)
{
    SDL_LockMutex(m_Mutex);
}

void Audio_Device_Unlock(const SDL_AudioDeviceID id)
{
    SDL_UnlockMutex(m_Mutex);
}
