#include <trx/av/audio_internal.h>

SDL_AudioDeviceID Audio_Device_Open(const SDL_AudioSpec *const spec)
{
    SDL_AudioSpec delivered;
    return SDL_OpenAudioDevice(nullptr, 0, spec, &delivered, 0);
}

void Audio_Device_Start(const SDL_AudioDeviceID id)
{
    SDL_PauseAudioDevice(id, 0);
}

void Audio_Device_Stop(const SDL_AudioDeviceID id)
{
    SDL_PauseAudioDevice(id, 1);
}

void Audio_Device_Close(const SDL_AudioDeviceID id)
{
    SDL_CloseAudioDevice(id);
}

void Audio_Device_Lock(const SDL_AudioDeviceID id)
{
    SDL_LockAudioDevice(id);
}

void Audio_Device_Unlock(const SDL_AudioDeviceID id)
{
    SDL_UnlockAudioDevice(id);
}
