#pragma once

#include <stddef.h>
#include <stdint.h>

// Holds the game for the given number of milliseconds. Where the platform
// runs the game in turns with others, as the browser does, it also gives them
// their turn, even when asked to hold for none.
void Clock_Delay(int32_t ms);

// Says how many frames run now, from how far the game is behind real time and
// how long a frame lasts, both in ticks of SDL's performance counter. What the
// platform does not make up for is taken off the lag.
int32_t Clock_GetDueFrames(double *lag, double frame);

// Disables any kind of waiting in Clock_WaitTick
void Clock_DisableWait(void);

// Restores the waiting Clock_DisableWait turned off.
void Clock_EnableWait(void);

// Reports whether frames are paced to real time. Frames run as fast as possible
// when pacing is disabled.
bool Clock_IsRealTime(void);

// Counts time in frames: every Clock_WaitTick moves the clock on by 1/fps. Zero
// goes back to real time, carrying on from where the frame count reached.
void Clock_EnableFixedFPS(int32_t fps);

void Clock_SyncTick(void);
int32_t Clock_WaitTick(void);

size_t Clock_GetDateTime(char *buffer, size_t size);

int32_t Clock_GetFrameAdvance(void);
int32_t Clock_GetCurrentFPS(void);

void Clock_SetSimSpeed(double new_speed);
double Clock_GetRealTime(void);
double Clock_GetSimTime(void);
