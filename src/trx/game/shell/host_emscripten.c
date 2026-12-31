#include <trx/game/shell/host.h>

#include <SDL2/SDL.h>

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
}

void Shell_Host_SyncStorage(void)
{
}

void Shell_Host_WaitForStart(void)
{
}
