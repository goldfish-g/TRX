// SDL has the browser fetch its sound on the page's own thread, the one that
// draws, so that every slow frame can be heard. Here a thread of the game's
// own mixes a little ahead into a ring, and the browser's sound thread plays
// from there.

#include <trx/av/audio_internal.h>
#include <trx/core/log.h>
#include <trx/core/utils.h>

#include <SDL2/SDL_mutex.h>
#include <SDL2/SDL_thread.h>
#include <SDL2/SDL_timer.h>
#include <emscripten.h>
#include <emscripten/threading.h>
#include <errno.h>
#include <limits.h>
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

// The player in the browser reads and writes this too. The counters are of
// frames and only ever grow.
typedef struct {
    _Atomic int32_t played;
    _Atomic int32_t mixed;
    _Atomic int32_t gaps;
    // Whether the player has nothing to play right now.
    int32_t is_dry;
    // How many frames the player may take at once.
    _Atomic int32_t least;
    int32_t padding[3];
    float frames[M_RING_FRAMES][AUDIO_WORKING_CHANNELS];
} M_RING;

static M_RING m_Ring;
static SDL_AudioSpec m_Spec;
static SDL_AudioStream *m_Resampler = nullptr;
static int32_t m_Rate = 0;
static SDL_mutex *m_Mutex = nullptr;
static SDL_Thread *m_Thread = nullptr;
static atomic_bool m_ShouldStop = false;

// Starts the player and returns the rate it plays at, or 0 without one.
// clang-format off
EM_JS(int32_t, M_StartPlayer, (M_RING * ring, int32_t ring_frames), {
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

    const memory = wasmMemory.buffer;
    const views = (memory, ring, size) =>
        [new Int32Array(memory, ring, 8), new Float32Array(memory, ring + 32, size)];
    const size = ring_frames * 2;
    let context;
    try {
        context = new Context();
    } catch {
        return 0;
    }
    const player = { context, node: null };
    Module['sound'] = player;

    const playFromWorklet = async () => {
        const source = `
            const take = ${take};
            const views = ${views};
            registerProcessor('trx-player', class extends AudioWorkletProcessor {
                constructor({ processorOptions: { memory, ring, size } }) {
                    super();
                    this.views = views(memory, ring, size);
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
        if (player.node !== null || context.state === 'closed') {
            return;
        }
        player.node = new AudioWorkletNode(context, 'trx-player', {
            numberOfInputs: 0,
            outputChannelCount: [2],
            processorOptions: { memory, ring, size },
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
    const playFromPage = (reason) => {
        if (player.node !== null || context.state === 'closed') {
            return;
        }
        console.warn("The page's own thread plays the sound: " + reason);
        const [control, frames] = views(memory, ring, size);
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
    const int32_t frame_size = sizeof(m_Ring.frames[0]);
    int32_t mixed = atomic_load(&m_Ring.mixed);
    while (true) {
        const int32_t at = mixed & (M_RING_FRAMES - 1);
        const int32_t got = SDL_AudioStreamGet(
            m_Resampler, &m_Ring.frames[at], (M_RING_FRAMES - at) * frame_size);
        if (got <= 0) {
            break;
        }
        mixed += got / frame_size;
    }
    atomic_store(&m_Ring.mixed, mixed);
}

static int32_t M_Thread(void *const user_data)
{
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
            gaps = atomic_load(&m_Ring.gaps);
        } else if (gaps != atomic_load(&m_Ring.gaps)) {
            if (gaps == 0) {
                emscripten_console_log(
                    "The sound had a gap: from now on more of it is ready.");
            }
            gaps = atomic_load(&m_Ring.gaps);
            ready_ms = MIN(ready_ms + M_MORE_MS, M_MOST_MS);
        }

        const int32_t played = atomic_load(&m_Ring.played);
        const int32_t ready = atomic_load(&m_Ring.mixed) - played;
        const int32_t wanted =
            m_Rate / 1000 * ready_ms + atomic_load(&m_Ring.least);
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
        if (emscripten_futex_wait(&m_Ring.played, played, M_LOOK_MS)
            != -ETIMEDOUT) {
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
    return 0;
}

SDL_AudioDeviceID Audio_Device_Open(const SDL_AudioSpec *const spec)
{
    memset(&m_Ring, 0, sizeof(m_Ring));
    m_Spec = *spec;
    m_Rate = M_StartPlayer(&m_Ring, M_RING_FRAMES);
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
    m_Thread = SDL_CreateThread(M_Thread, "audio mixer", nullptr);
    if (m_Thread == nullptr) {
        LOG_ERROR("Failed to start the audio mixer: %s", SDL_GetError());
    }
}

void Audio_Device_Stop(const SDL_AudioDeviceID id)
{
    if (m_Thread != nullptr) {
        atomic_store(&m_ShouldStop, true);
        emscripten_futex_wake(&m_Ring.played, INT_MAX);
        SDL_WaitThread(m_Thread, nullptr);
        m_Thread = nullptr;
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
