#pragma once

#include <trx/game/input/common.h>

union SDL_Event;

// How many buttons there are that have no role of their own.
#define TOUCH_EXTRA_BUTTON_COUNT 4

void TouchOverlay_Init(void);
void TouchOverlay_Shutdown(void);

void TouchOverlay_SetVisible(bool visible);
bool TouchOverlay_IsVisible(void);

void TouchOverlay_Draw(void);

// How far the buttons at the top center reach down the window, in pixels: what
// is drawn there has to start below them. 0 while the buttons are not shown.
float TouchOverlay_GetTopCenterBottom(void);

// Returns true if the event was consumed by the touch overlay.
bool TouchOverlay_ProcessEvent(const union SDL_Event *event);

// Returns true if any finger is currently touching the screen.
bool TouchOverlay_HasAnyFingerDown(void);

// While taps are wanted, a finger that comes down anywhere on the screen is
// one, on a button or beside them all. Taking it returns true once for each.
void TouchOverlay_SetTapsWanted(bool wanted);
bool TouchOverlay_TakeTap(void);

// Metadata exposed to the input backend for default binding generation.
int32_t TouchOverlay_GetPositionCount(void);

// The position of an extra button. Their indices start at 0, and the numbers
// shown on them at 1.
int32_t TouchOverlay_GetExtraPosition(int32_t index);
INPUT_ROLE TouchOverlay_GetPositionDefaultRole(int32_t position);

// Selection mode for touch remap listen phase.
// In selection mode, finger-down events record which position was tapped
// instead of triggering input actions.
void TouchOverlay_EnterSelectionMode(void);
void TouchOverlay_ExitSelectionMode(void);
int32_t TouchOverlay_GetSelectedPosition(void); // returns -1 if none selected
