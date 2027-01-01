#pragma once

#include <trx/core/colors.h>

#include <stdint.h>

// The numbers 1 to 4 that stand on the extra touch buttons. The buttons and the
// text that names them draw the same ones. They look like the icons of the
// other buttons, white with a dark edge; those of the game's font come in the
// color of its text, which is hard to read on a button.

// The height of a number, in the pixels of an icon.
#define TOUCH_NUMBER_HEIGHT 13

// Returns the width of a number, in the pixels of an icon.
int32_t TouchNumber_GetWidth(int32_t number);

// Draws a number with its top left corner at (x, y). pixel is how large a pixel
// of an icon is on the screen.
void TouchNumber_Draw(
    float x, float y, int32_t z, float pixel, int32_t number, RGBA_8888 color);
