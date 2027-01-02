#include <trx/game/ui/touch_number.h>

#include <trx/game/ui/draw.h>

#include <math.h>

#define M_ROWS 11

// The pixels of the numbers, side by side and without the edge around them.
// Each number ends at the right end of its column.
// clang-format off
static const uint8_t m_Pixels[M_ROWS][4] = {
    { 0b00001100, 0b01111110, 0b01111110, 0b00000110 },
    { 0b00011100, 0b11111111, 0b11111111, 0b00001110 },
    { 0b00111100, 0b11000011, 0b11000011, 0b00011110 },
    { 0b00101100, 0b00000011, 0b00000011, 0b00110110 },
    { 0b00001100, 0b00000110, 0b00011111, 0b01100110 },
    { 0b00001100, 0b00001100, 0b00011110, 0b11000110 },
    { 0b00001100, 0b00011000, 0b00011111, 0b11111111 },
    { 0b00001100, 0b00110000, 0b00000011, 0b11111111 },
    { 0b00001100, 0b01100000, 0b11000011, 0b00000110 },
    { 0b00111111, 0b11111111, 0b11111111, 0b00000110 },
    { 0b00111111, 0b11111111, 0b01111110, 0b00000110 },
};
// clang-format on

static const int32_t m_Columns[4] = { 6, 8, 8, 8 };

// Returns the pixels of a row, counted with the edge.
static int32_t M_GetRow(const int32_t row, const int32_t number)
{
    return row >= 1 && row <= M_ROWS ? m_Pixels[row - 1][number - 1] << 1 : 0;
}

// Draws the pixels of a row whose bits are set, a run of them at a time.
static void M_DrawRow(
    const int32_t bits, const int32_t width, const float x, const int32_t y0,
    const int32_t y1, const int32_t z, const float pixel, const RGBA_8888 color)
{
    int32_t x0 = 0;
    for (int32_t col = 0; col <= width; col++) {
        // A run starts or ends between this pixel and the last.
        const int32_t edge = ((bits << 1) >> (width - col)) & 0b11;
        const int32_t x1 = (int32_t)roundf(x + col * pixel);
        if (edge == 0b01) {
            x0 = x1;
        } else if (edge == 0b10) {
            UI_ScheduleDrawScreenFlatQuad(x0, y0, z, x1 - x0, y1 - y0, color);
        }
    }
}

int32_t TouchNumber_GetWidth(const int32_t number)
{
    return m_Columns[number - 1] + 2;
}

void TouchNumber_Draw(
    const float x, const float y, const int32_t z, const float pixel,
    const int32_t number, const RGBA_8888 color)
{
    const int32_t width = TouchNumber_GetWidth(number);
    for (int32_t row = 0; row < TOUCH_NUMBER_HEIGHT; row++) {
        const int32_t y0 = (int32_t)roundf(y + row * pixel);
        const int32_t y1 = (int32_t)roundf(y + (row + 1) * pixel);
        const int32_t bits = M_GetRow(row, number);
        const int32_t edge = (bits << 1 | bits >> 1 | M_GetRow(row - 1, number)
                              | M_GetRow(row + 1, number))
            & ~bits;
        M_DrawRow(
            edge, width, x, y0, y1, z, pixel, (RGBA_8888) { .a = color.a });
        M_DrawRow(bits, width, x, y0, y1, z, pixel, color);
    }
}
