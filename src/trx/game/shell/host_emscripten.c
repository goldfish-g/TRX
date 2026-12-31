#include <trx/core/memory.h>
#include <trx/core/strings.h>
#include <trx/game/lua/guard.h>
#include <trx/game/shell/host.h>
#include <trx/version.h>

#include <SDL2/SDL.h>
#include <emscripten.h>
#include <stdlib.h>

// The folder that holds one storage folder for each game. The page mounts them
// from a place that outlives the session, such as IndexedDB.
#define M_STORAGE_ROOT "/persist"

static bool m_HasStarted = false;

// The page answers through the functions that it hands over as
// Module.trxAdapters. The game waits for the promise of an adapter. A rejected
// promise is reported, and the game goes on.
// clang-format off
EM_ASYNC_JS(void, M_AwaitAdapter, (const char *name, const char *arg), {
    const adapter = UTF8ToString(name);
    try {
        await Module.trxAdapters[adapter](arg ? UTF8ToString(arg) : undefined);
    } catch (error) {
        err('trxAdapters.' + adapter + ' failed: ' + error);
    }
})

EM_JS(void, M_CallAdapter, (const char *name), {
    Module.trxAdapters[UTF8ToString(name)]();
})
// clang-format on

static void M_SetStorageDir(
    const char *const env_name, const char *const storage_dir,
    const char *const folder)
{
    char *const dir = String_Format("%s/%s", storage_dir, folder);
    setenv(env_name, dir, true);
    Memory_Free(dir);
}

// Tells the page the version of the engine that it has loaded.
EMSCRIPTEN_KEEPALIVE const char *trx_get_version(void)
{
    return g_TRXVersion;
}

void Shell_Host_SetupSDL(void)
{
    // Leaves the keys typed into the rest of the page to the page.
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
}

uint32_t Shell_Host_GetWindowFlags(void)
{
    return SDL_WINDOW_ALLOW_HIGHDPI;
}

SHELL_SIZE Shell_Host_GetWindowSize(SDL_Window *const window)
{
    // On a high density display, the canvas has more pixels than the size that
    // the page gives it.
    SHELL_SIZE result;
    SDL_GL_GetDrawableSize(window, &result.w, &result.h);
    return result;
}

bool Shell_Host_OwnsWindow(void)
{
    return false;
}

void Shell_Host_OpenStorage(const SHELL_GAME *const game)
{
    if (game == nullptr) {
        return;
    }
    char *const storage_dir =
        String_Format("%s/%s", M_STORAGE_ROOT, game->name);
    M_AwaitAdapter("mountPersistence", storage_dir);
    M_AwaitAdapter("syncPersistenceIn", nullptr);
    M_SetStorageDir("TRX_CONFIG_DIR", storage_dir, "cfg");
    M_SetStorageDir("TRX_SAVES_DIR", storage_dir, "saves");
    Memory_Free(storage_dir);
}

void Shell_Host_SyncStorage(void)
{
    M_CallAdapter("flushPersistence");
}

void Shell_Host_WaitForStart(void)
{
    // The page may play sound from the first click on. A second game started
    // on the same page does not wait again.
    if (m_HasStarted) {
        return;
    }
    M_AwaitAdapter("startGate", nullptr);
    m_HasStarted = true;
    // No script ran during the wait.
    LUA_Guard_Heartbeat();
}
