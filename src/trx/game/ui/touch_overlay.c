#include <trx/game/ui/touch_overlay.h>

#include <trx/config.h>
#include <trx/core/colors.h>
#include <trx/core/subsystem.h>
#include <trx/core/utils.h>
#include <trx/game/game/state.h>
#include <trx/game/input/backends/touch.h>
#include <trx/game/input/common.h>
#include <trx/game/lara/common.h>
#include <trx/game/objects.h>
#include <trx/game/output/common.h>
#include <trx/game/output/const.h>
#include <trx/game/output/state.h>
#include <trx/game/output/textures.h>
#include <trx/game/ui/common.h>
#include <trx/game/ui/draw.h>
#include <trx/game/viewport.h>
#include <trx/gl/renderer.h>

#include <SDL2/SDL_events.h>
#include <math.h>
#include <string.h>

// Touch positions identify each assignable location on the overlay:
//   0..3: virtual D-pad directions (UP, DOWN, LEFT, RIGHT).
//   4+:   action/system buttons, one per non-dpad button def.
#define M_POS_DPAD_UP 0
#define M_POS_DPAD_DOWN 1
#define M_POS_DPAD_LEFT 2
#define M_POS_DPAD_RIGHT 3
#define M_POS_BUTTON_BASE 4

// The D-pad occupies button def 0 but expands to positions 0..3; non-dpad
// button defs start at def index 1, which maps to position 4.
#define M_DEF_TO_POS(def_idx) ((def_idx) + M_POS_BUTTON_BASE - 1)
#define M_POS_TO_DEF(pos) ((pos) - M_POS_BUTTON_BASE + 1)

#define M_MAX_FINGERS 10
#define M_DPAD_DIR_THRESHOLD 0.38f
#define M_DPAD_THUMB_LIMIT 0.68f
#define M_DPAD_THUMB_RATIO 0.25f
#define M_DPAD_BASE_SCALE 1.2f
#define M_HIT_GENEROSITY 1.2f
#define M_FINGER_RADIUS 0.020f
#define M_BORDER_RATIO 0.004f
#define M_ICON_SCALE 1.4f
#define M_DRAW_WEAPON_ALT_OFFSET_X 0.21f
#define M_DRAW_WEAPON_ALT_OFFSET_Y 0.32f
// How finely the size of controls that find no room is worked out: halved this
// many times over.
#define M_FIT_STEPS 12

// Sprite index offsets within O_ALPHABET for touch overlay icons.
// Must match mapping_touch.txt and text_autogen.def.
#define M_SPRITE_JUMP 782
#define M_SPRITE_CROUCH 783
#define M_SPRITE_WALK 784
#define M_SPRITE_RUN 785
#define M_SPRITE_DRAW_WEAPON 786
#define M_SPRITE_LOOK 787
#define M_SPRITE_ACTION 788
#define M_SPRITE_ROLL 789
#define M_SPRITE_MENU 790
#define M_SPRITE_PAUSE 791
#define M_SPRITE_BULLET 792
#define M_SPRITE_SWIM 793

#define M_DIGIT_COLUMNS 8
#define M_DIGIT_ROWS 11
// How many pixels of a digit fit beside each other in an icon, so that they
// match those of the icon sprites.
#define M_ICON_PIXELS 15

#define M_NUM_BUTTON_DEFS ((int32_t)ARRAY_SIZE(m_ButtonDefs))
#define M_MAX_BUTTONS M_NUM_BUTTON_DEFS

// D-pad expands its single def into four positions; all other defs map 1:1.
#define M_NUM_POSITIONS (M_POS_BUTTON_BASE + M_NUM_BUTTON_DEFS - 1)

typedef enum {
    M_ANCHOR_BOTTOM_LEFT,
    M_ANCHOR_BOTTOM_RIGHT,
    M_ANCHOR_TOP_CENTER,
    M_ANCHOR_RIGHT,
} M_TOUCH_ANCHOR;

typedef struct {
    INPUT_ROLE role;
    M_TOUCH_ANCHOR anchor;
    float offset_x;
    float offset_y;
    float radius;
    // Engine feature this button represents. The button is only shown when
    // the predicate returns true. nullptr means the button is not tied to
    // any feature and is always shown.
    bool (*is_feature_enabled)(void);
    bool is_dpad;
    // The number on an extra button, or 0 for any other button. The extra
    // buttons have no role of their own, and show only once the player or
    // the game puts one on them.
    int32_t extra_number;
} M_TOUCH_BUTTON_DEF;

typedef struct {
    float cx;
    float cy;
    float radius;
    bool visible;
    bool active;
    INPUT_ROLE role;
    bool is_dpad;
    int32_t def_index;
} M_TOUCH_BUTTON;

// How the controls stand in the window.
typedef struct {
    float btn_scale;
    float dpad_scale;
    // How far above their usual place the buttons at the right stand.
    float lift;
} M_TOUCH_FIT;

typedef struct {
    SDL_FingerID id;
    float x;
    float y;
    bool active;
    // The window has changed size since the finger last moved, so where it is
    // now is not known.
    bool lost;
} M_FINGER_STATE;

static bool M_IsSprintEnabled(void);
static bool M_IsCrouchEnabled(void);

// The numbers on the extra buttons, side by side. Those of the game's font come
// in the color of its text, which is hard to read next to the icons.
// clang-format off
static const uint8_t m_Digits[M_DIGIT_ROWS][4] = {
    { 0b00011000, 0b01111110, 0b01111110, 0b00000110 },
    { 0b00111000, 0b11111111, 0b11111111, 0b00001110 },
    { 0b01111000, 0b11000011, 0b11000011, 0b00011110 },
    { 0b01011000, 0b00000011, 0b00000011, 0b00110110 },
    { 0b00011000, 0b00000110, 0b00011111, 0b01100110 },
    { 0b00011000, 0b00001100, 0b00011110, 0b11000110 },
    { 0b00011000, 0b00011000, 0b00011111, 0b11111111 },
    { 0b00011000, 0b00110000, 0b00000011, 0b11111111 },
    { 0b00011000, 0b01100000, 0b11000011, 0b00000110 },
    { 0b01111110, 0b11111111, 0b11111111, 0b00000110 },
    { 0b01111110, 0b11111111, 0b01111110, 0b00000110 },
};
// clang-format on

// Button layout matching the WebGL implementation.
// Sizes/offsets are fractions of the window's min(width, height). The buttons
// use the whole window, bars included, because that is what the events of a
// touch screen refer to.
// Saved bindings refer to a button by its place in this list, so new buttons go
// to the end.
// Draw-weapon's offset is resolved at layout time: when sprint is enabled it
// moves out of the way so sprint can take the slot right of jump.
// clang-format off
static const M_TOUCH_BUTTON_DEF m_ButtonDefs[] = {
    // D-pad
    { .role = INPUT_ROLE_UP,          .anchor = M_ANCHOR_BOTTOM_LEFT,  .offset_x = 0.15f, .offset_y = 0.15f, .radius = 0.11f, .is_dpad = true },

    // Main action buttons
    { .role = INPUT_ROLE_JUMP,        .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.10f, .offset_y = 0.10f, .radius = 0.065f },
    { .role = INPUT_ROLE_ACTION,      .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.21f, .offset_y = 0.21f, .radius = 0.065f },

    // Orbit buttons around ACTION
    { .role = INPUT_ROLE_SLOW,        .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.32f, .offset_y = 0.21f, .radius = 0.035f },
    { .role = INPUT_ROLE_LOOK,        .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.29f, .offset_y = 0.13f, .radius = 0.035f },
    { .role = INPUT_ROLE_ROLL,        .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.21f, .offset_y = 0.10f, .radius = 0.035f },
    { .role = INPUT_ROLE_DRAW_WEAPON, .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.10f, .offset_y = 0.21f, .radius = 0.035f },
    { .role = INPUT_ROLE_SPRINT,      .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.10f, .offset_y = 0.21f, .radius = 0.035f, .is_feature_enabled = M_IsSprintEnabled },
    { .role = INPUT_ROLE_CROUCH,      .anchor = M_ANCHOR_BOTTOM_RIGHT, .offset_x = 0.13f, .offset_y = 0.29f, .radius = 0.035f, .is_feature_enabled = M_IsCrouchEnabled },

    // Top bar
    { .role = INPUT_ROLE_INVENTORY,   .anchor = M_ANCHOR_TOP_CENTER,   .offset_x = -0.05f, .offset_y = 0.04f, .radius = 0.03f },
    { .role = INPUT_ROLE_PAUSE,       .anchor = M_ANCHOR_TOP_CENTER,   .offset_x = 0.05f, .offset_y = 0.04f, .radius = 0.03f },

    // Extra buttons, see M_LayOutExtraButtons for where they stand
    { .role = (INPUT_ROLE)-1,         .anchor = M_ANCHOR_RIGHT,        .radius = 0.03f, .extra_number = 1 },
    { .role = (INPUT_ROLE)-1,         .anchor = M_ANCHOR_RIGHT,        .radius = 0.03f, .extra_number = 2 },
    { .role = (INPUT_ROLE)-1,         .anchor = M_ANCHOR_RIGHT,        .radius = 0.03f, .extra_number = 3 },
    { .role = (INPUT_ROLE)-1,         .anchor = M_ANCHOR_RIGHT,        .radius = 0.03f, .extra_number = 4 },
};
// clang-format on

static bool m_Visible = false;
static M_TOUCH_BUTTON m_Buttons[M_MAX_BUTTONS];
static int32_t m_NumButtons = 0;
static int32_t m_LayoutWidth = 0;
static int32_t m_LayoutHeight = 0;
static M_FINGER_STATE m_Fingers[M_MAX_FINGERS];
static float m_FingerRadius = 0.0f;
static float m_BorderThickness = 0.0f;

static SDL_FingerID m_DpadFingerId = -1;
static bool m_DpadActive = false;
static float m_DpadThumbX = 0.0f;
static float m_DpadThumbY = 0.0f;

static bool m_SelectionMode = false;
static int32_t m_SelectedPosition = -1;
static bool m_WasVisibleBeforeSelection = false;
static int32_t m_SelectionFingerCount = 0;

// Whether a finger anywhere on the screen counts as a tap, and one came down.
static bool m_AreTapsWanted = false;
static bool m_HasTap = false;

// Dark centre of each button.
static const RGBA_8888 m_DiscNormal = { .r = 30, .g = 30, .b = 30, .a = 120 };
static const RGBA_8888 m_DiscActive = { .r = 30, .g = 30, .b = 30, .a = 210 };
// Bright outline ring.
static const RGBA_8888 m_RingNormal = {
    .r = 255, .g = 255, .b = 255, .a = 120
};
static const RGBA_8888 m_RingActive = {
    .r = 255, .g = 255, .b = 255, .a = 220
};
// Icon glyph tint.
static const RGBA_8888 m_BorderNormal = {
    .r = 255, .g = 255, .b = 255, .a = 113
};
static const RGBA_8888 m_BorderActive = {
    .r = 255, .g = 255, .b = 255, .a = 239
};

static bool M_IsSprintEnabled(void)
{
    return g_Config.gameplay.enable_sprint;
}

static bool M_IsCrouchEnabled(void)
{
    return g_Config.gameplay.enable_crawling;
}

static bool M_IsDefEnabled(const M_TOUCH_BUTTON_DEF *const def)
{
    if (def->extra_number != 0) {
        const int32_t pos = M_DEF_TO_POS((int32_t)(def - m_ButtonDefs));
        return m_SelectionMode || Touch_IsPositionBound(pos);
    }
    return def->is_feature_enabled == nullptr || def->is_feature_enabled();
}

// Draw-weapon's offsets are context-dependent: it moves to make room for
// sprint when that feature is enabled.
static void M_GetDefOffset(
    const M_TOUCH_BUTTON_DEF *const def, float *const out_x, float *const out_y)
{
    if (def->role == INPUT_ROLE_DRAW_WEAPON && M_IsSprintEnabled()) {
        *out_x = M_DRAW_WEAPON_ALT_OFFSET_X;
        *out_y = M_DRAW_WEAPON_ALT_OFFSET_Y;
        return;
    }
    *out_x = def->offset_x;
    *out_y = def->offset_y;
}

// How far the buttons at the right have to move up, so that the stick takes
// none of the presses on them. That is not at all while it does not reach them.
static float M_GetLift(
    const float vw, const float btn_ref, const float dpad_ref)
{
    const M_TOUCH_BUTTON_DEF *const dpad = &m_ButtonDefs[0];
    float lift = 0.0f;
    bool is_clear;
    do {
        is_clear = true;
        for (int32_t i = 0; i < M_NUM_BUTTON_DEFS; i++) {
            const M_TOUCH_BUTTON_DEF *const def = &m_ButtonDefs[i];
            if (def->anchor != M_ANCHOR_BOTTOM_RIGHT || !M_IsDefEnabled(def)) {
                continue;
            }
            float offset_x;
            float offset_y;
            M_GetDefOffset(def, &offset_x, &offset_y);
            const float dx =
                vw - offset_x * btn_ref - dpad->offset_x * dpad_ref;
            const float dy =
                offset_y * btn_ref + lift - dpad->offset_y * dpad_ref;
            const float reach = dpad->radius * dpad_ref * M_HIT_GENEROSITY
                + def->radius * btn_ref;
            if (dx * dx + dy * dy < reach * reach) {
                // Half a pixel more, or rounding could bring it back here.
                lift += sqrtf(reach * reach - dx * dx) - dy + 0.5f;
                is_clear = false;
            }
        }
    } while (!is_clear);
    return lift;
}

// Whether the buttons at the right have room at these sizes. Where they moved
// up, they have to stay below the area in which those at the top react, or a
// press on the highest one would open a menu as well.
static bool M_TryFit(
    const float vw, const float vh, const float ref, M_TOUCH_FIT *const fit)
{
    const float btn_ref = ref * fit->btn_scale;
    fit->lift =
        M_GetLift(vw, btn_ref, ref * fit->dpad_scale * M_DPAD_BASE_SCALE);
    if (fit->lift <= 0.0f) {
        return true;
    }

    float top_bar = 0.0f;
    float highest = 0.0f;
    for (int32_t i = 0; i < M_NUM_BUTTON_DEFS; i++) {
        const M_TOUCH_BUTTON_DEF *const def = &m_ButtonDefs[i];
        if (!M_IsDefEnabled(def)) {
            continue;
        }
        float offset_x;
        float offset_y;
        M_GetDefOffset(def, &offset_x, &offset_y);
        if (def->anchor == M_ANCHOR_TOP_CENTER) {
            const float reach =
                def->radius * M_HIT_GENEROSITY + M_FINGER_RADIUS;
            top_bar = MAX(top_bar, (offset_y + reach) * btn_ref);
        } else if (def->anchor == M_ANCHOR_BOTTOM_RIGHT) {
            highest = MAX(highest, (offset_y + def->radius) * btn_ref);
        }
    }
    return highest + fit->lift <= vh - top_bar;
}

// The controls have the sizes the player picked. Where the stick would lie on
// buttons at those sizes, the buttons move up until it does not, all of them
// together. Only where the window is not high enough for that, buttons and
// stick get smaller, both by the same factor and no more than they have to.
static M_TOUCH_FIT M_GetFit(const float vw, const float vh)
{
    const float ref = MIN(vw, vh);
    const M_TOUCH_FIT wanted = {
        .btn_scale = g_Config.input.touch_button_scale,
        .dpad_scale = g_Config.input.touch_dpad_scale,
    };
    M_TOUCH_FIT fit = wanted;
    if (M_TryFit(vw, vh, ref, &fit)) {
        return fit;
    }

    float fits = 0.0f;
    float step = 1.0f;
    M_TOUCH_FIT result = {};
    for (int32_t i = 0; i < M_FIT_STEPS; i++) {
        step /= 2.0f;
        fit.btn_scale = wanted.btn_scale * (fits + step);
        fit.dpad_scale = wanted.dpad_scale * (fits + step);
        if (M_TryFit(vw, vh, ref, &fit)) {
            fits += step;
            result = fit;
        }
    }
    return result;
}

// Stands the extra buttons in a column, as close to each other and to the edge
// of the screen as the buttons at the bottom right, and in the middle between
// the highest of those and the top of the screen. In too little room they get
// smaller.
static void M_LayOutExtraButtons(const float vh)
{
    M_TOUCH_BUTTON *column[TOUCH_EXTRA_BUTTON_COUNT];
    int32_t count = 0;
    float right = 0.0f;
    float bottom = vh;
    const M_TOUCH_BUTTON *walk = nullptr;
    const M_TOUCH_BUTTON *look = nullptr;
    for (int32_t i = 0; i < m_NumButtons; i++) {
        M_TOUCH_BUTTON *const btn = &m_Buttons[i];
        const M_TOUCH_BUTTON_DEF *const def = &m_ButtonDefs[btn->def_index];
        if (def->extra_number != 0) {
            column[count++] = btn;
        } else if (def->anchor == M_ANCHOR_BOTTOM_RIGHT) {
            right = MAX(right, btn->cx + btn->radius);
            bottom = MIN(bottom, btn->cy - btn->radius);
        }
        if (def->role == INPUT_ROLE_SLOW) {
            walk = btn;
        } else if (def->role == INPUT_ROLE_LOOK) {
            look = btn;
        }
    }
    if (count == 0) {
        return;
    }

    // The gap between two small buttons side by side.
    const float gap = hypotf(walk->cx - look->cx, walk->cy - look->cy)
        - walk->radius - look->radius;
    const float step = 2.0f * column[0]->radius + gap;
    const float scale = MIN(1.0f, bottom / (count * step - gap));
    for (int32_t i = 0; i < count; i++) {
        column[i]->radius *= scale;
        column[i]->cx = right - column[i]->radius;
        column[i]->cy = bottom / 2.0f + (i - (count - 1) / 2.0f) * step * scale;
    }
}

static void M_ComputeButtonLayout(void)
{
    const int32_t vw = Viewport_GetWidth(VIEWPORT_WINDOW);
    const int32_t vh = Viewport_GetHeight(VIEWPORT_WINDOW);
    if (vw <= 0 || vh <= 0) {
        m_NumButtons = 0;
        return;
    }

    // Turning or unfolding a phone moves the buttons under a resting finger.
    // It must not press the ones it happens to end up on.
    if (vw != m_LayoutWidth || vh != m_LayoutHeight) {
        m_LayoutWidth = vw;
        m_LayoutHeight = vh;
        for (int32_t i = 0; i < M_MAX_FINGERS; i++) {
            m_Fingers[i].lost = true;
        }
    }

    const float ref = (float)(vw < vh ? vw : vh);
    const M_TOUCH_FIT fit = M_GetFit(vw, vh);
    const float btn_scale = fit.btn_scale;
    const float dpad_scale = fit.dpad_scale;

    m_FingerRadius = M_FINGER_RADIUS * ref * btn_scale;
    m_BorderThickness = ref * M_BORDER_RATIO * btn_scale;

    m_NumButtons = 0;
    for (int32_t i = 0; i < M_NUM_BUTTON_DEFS; i++) {
        const M_TOUCH_BUTTON_DEF *def = &m_ButtonDefs[i];
        if (!M_IsDefEnabled(def)) {
            // A button that goes away under a finger lets go.
            Touch_SetPositionState(M_DEF_TO_POS(i), false);
            continue;
        }

        const float scale =
            def->is_dpad ? (dpad_scale * M_DPAD_BASE_SCALE) : btn_scale;

        float offset_x;
        float offset_y;
        M_GetDefOffset(def, &offset_x, &offset_y);

        M_TOUCH_BUTTON *btn = &m_Buttons[m_NumButtons];
        btn->def_index = i;
        btn->role = def->role;
        btn->is_dpad = def->is_dpad;
        btn->radius = def->radius * ref * scale;
        btn->active = false;
        btn->visible = true;

        float ax, ay;
        switch (def->anchor) {
        case M_ANCHOR_BOTTOM_LEFT:
            ax = 0.0f;
            ay = (float)vh;
            btn->cx = ax + offset_x * ref * scale;
            btn->cy = ay - offset_y * ref * scale;
            break;
        case M_ANCHOR_BOTTOM_RIGHT:
            ax = (float)vw;
            ay = (float)vh;
            btn->cx = ax - offset_x * ref * scale;
            btn->cy = ay - offset_y * ref * scale - fit.lift;
            break;
        case M_ANCHOR_TOP_CENTER:
            ax = (float)vw / 2.0f;
            ay = 0.0f;
            btn->cx = ax + offset_x * ref * scale;
            btn->cy = ay + offset_y * ref * scale;
            break;
        case M_ANCHOR_RIGHT:
            break;
        }

        m_NumButtons++;
    }
    M_LayOutExtraButtons(vh);
}

static int32_t M_GetGlyphIndex(const INPUT_ROLE role)
{
    // clang-format off
    switch (role) {
    case INPUT_ROLE_JUMP: {
        const LARA_INFO *const lara = Lara_GetLaraInfo();
        if (Game_IsPlaying() && lara != nullptr
            && (lara->water_status == LWS_UNDERWATER
                || lara->water_status == LWS_SURFACE
                || lara->water_status == LWS_CHEAT)) {
            return M_SPRITE_SWIM;
        }
        return M_SPRITE_JUMP;
    }
    case INPUT_ROLE_SLOW:        return M_SPRITE_WALK;
    case INPUT_ROLE_SPRINT:      return M_SPRITE_RUN;
    case INPUT_ROLE_CROUCH:      return M_SPRITE_CROUCH;
    case INPUT_ROLE_DRAW_WEAPON: return M_SPRITE_DRAW_WEAPON;
    case INPUT_ROLE_LOOK:        return M_SPRITE_LOOK;
    case INPUT_ROLE_ACTION: {
        const LARA_INFO *const lara = Lara_GetLaraInfo();
        if (Game_IsPlaying() && lara != nullptr
            && (lara->gun_status == LGS_READY || lara->gun_status == LGS_DRAW
                || lara->gun_status == LGS_UNDRAW
                || lara->water_status == LWS_CHEAT)) {
            return M_SPRITE_BULLET;
        }
        return M_SPRITE_ACTION;
    }
    case INPUT_ROLE_ROLL:        return M_SPRITE_ROLL;
    case INPUT_ROLE_INVENTORY:   return M_SPRITE_MENU;
    case INPUT_ROLE_PAUSE:       return M_SPRITE_PAUSE;
    default:                     return -1;
    }
    // clang-format on
}

// Draw a touch sprite from O_ALPHABET centered at (cx, cy), scaled to fit
// within a square of side `diameter` pixels.
static void M_DrawTouchSprite(
    const int32_t cx, const int32_t cy, const int32_t z,
    const int32_t glyph_idx, const int32_t diameter, const RGBA_F colors[4])
{
    if (glyph_idx < 0 || diameter <= 0) {
        return;
    }
    const OBJECT *const alphabet = Object_Get(O_ALPHABET);
    if (alphabet == nullptr || !alphabet->loaded) {
        return;
    }
    const int32_t sprite_idx = alphabet->mesh_idx + glyph_idx;
    const SPRITE_TEXTURE *const spr = Output_GetSpriteTexture(sprite_idx);
    if (spr == nullptr) {
        return;
    }
    const int32_t sw = spr->x1 - spr->x0;
    const int32_t sh = spr->y1 - spr->y0;
    if (sw <= 0 || sh <= 0) {
        return;
    }
    const int32_t scale =
        (int32_t)((float)diameter * PHD_ONE / (sw > sh ? sw : sh));
    const int32_t scale_h = scale;
    const int32_t scale_v = scale;
    const int32_t sx =
        cx - (int32_t)((float)scale_h * (spr->x0 + spr->x1) / 2.0f / PHD_ONE);
    const int32_t sy =
        cy - (int32_t)((float)scale_v * (spr->y0 + spr->y1) / 2.0f / PHD_ONE);
    UI_ScheduleDrawScreenSprite(
        sx, sy, z, scale_h, scale_v, sprite_idx, colors);
}

static RGBA_8888 M_ApplyOpacity(const RGBA_8888 color, const float opacity)
{
    const float a = (float)color.a * opacity;
    return (RGBA_8888) {
        .r = color.r,
        .g = color.g,
        .b = color.b,
        .a = (uint8_t)(a < 0.0f ? 0.0f : (a > 255.0f ? 255.0f : a)),
    };
}

// Draws the number of an extra button in place of an icon.
static void M_DrawDigit(
    const int32_t cx, const int32_t cy, const int32_t z, const int32_t number,
    const int32_t diameter, const RGBA_8888 color)
{
    const float pixel = (float)diameter / M_ICON_PIXELS;
    const float x = cx - M_DIGIT_COLUMNS * pixel / 2.0f;
    const float y = cy - M_DIGIT_ROWS * pixel / 2.0f;
    for (int32_t row = 0; row < M_DIGIT_ROWS; row++) {
        const int32_t y0 = (int32_t)roundf(y + row * pixel);
        const int32_t y1 = (int32_t)roundf(y + (row + 1) * pixel);
        const int32_t bits = m_Digits[row][number - 1] << 1;
        int32_t x0 = 0;
        for (int32_t col = 0; col <= M_DIGIT_COLUMNS; col++) {
            // A run of pixels starts or ends between this column and the last.
            const int32_t edge = (bits >> (M_DIGIT_COLUMNS - col)) & 0b11;
            const int32_t x1 = (int32_t)roundf(x + col * pixel);
            if (edge == 0b01) {
                x0 = x1;
            } else if (edge == 0b10) {
                UI_ScheduleDrawScreenFlatQuad(
                    x0, y0, z, x1 - x0, y1 - y0, color);
            }
        }
    }
}

static void M_DrawButton(
    const M_TOUCH_BUTTON *const btn, const int32_t z, const float opacity)
{
    if (!btn->visible) {
        return;
    }

    const RGBA_8888 disc_raw = btn->active ? m_DiscActive : m_DiscNormal;
    const RGBA_8888 ring_raw = btn->active ? m_RingActive : m_RingNormal;
    const RGBA_8888 border_raw = btn->active ? m_BorderActive : m_BorderNormal;

    const int32_t cx = (int32_t)roundf(btn->cx);
    const int32_t cy = (int32_t)roundf(btn->cy);
    const int32_t r = (int32_t)roundf(btn->radius);
    const int32_t r_inner = r - (int32_t)roundf(m_BorderThickness);

    UI_ScheduleDrawScreenCircle(
        cx, cy, 0, r, z, M_ApplyOpacity(disc_raw, opacity));
    UI_ScheduleDrawScreenCircle(
        cx, cy, r_inner, r, z, M_ApplyOpacity(ring_raw, opacity));

    const int32_t pos = M_DEF_TO_POS(btn->def_index);
    const int32_t number = m_ButtonDefs[btn->def_index].extra_number;
    const int32_t icon_d = (int32_t)((float)r * M_ICON_SCALE);
    if (number != 0) {
        M_DrawDigit(
            cx, cy, z + 1, number, icon_d, M_ApplyOpacity(border_raw, opacity));
        return;
    }

    const int32_t glyph_idx = M_GetGlyphIndex(Touch_GetPositionRole(pos));
    const float icon_a = ((float)border_raw.a / 255.0f) * opacity;
    const RGBA_F icon_f = {
        .r = ((float)border_raw.r / 255.0f) * icon_a,
        .g = ((float)border_raw.g / 255.0f) * icon_a,
        .b = ((float)border_raw.b / 255.0f) * icon_a,
        .a = icon_a,
    };
    const RGBA_F icon_colors[4] = { icon_f, icon_f, icon_f, icon_f };
    M_DrawTouchSprite(cx, cy, z + 1, glyph_idx, icon_d, icon_colors);
}

static void M_DrawDpad(const int32_t z, const float opacity)
{
    const M_TOUCH_BUTTON *dpad = nullptr;
    for (int32_t i = 0; i < m_NumButtons; i++) {
        if (m_Buttons[i].is_dpad) {
            dpad = &m_Buttons[i];
            break;
        }
    }
    if (dpad == nullptr || !dpad->visible) {
        return;
    }

    const RGBA_8888 bg_disc = M_ApplyOpacity(m_DiscNormal, opacity);
    const RGBA_8888 bg_ring = M_ApplyOpacity(m_RingNormal, opacity);
    const RGBA_8888 thumb_col = M_ApplyOpacity(
        (RGBA_8888) { .r = 200, .g = 200, .b = 200, .a = 180 }, opacity);

    const int32_t cx = (int32_t)roundf(dpad->cx);
    const int32_t cy = (int32_t)roundf(dpad->cy);
    const int32_t r = (int32_t)roundf(dpad->radius);
    const int32_t border = (int32_t)roundf(m_BorderThickness);

    UI_ScheduleDrawScreenCircle(cx, cy, 0, r, z, bg_disc);
    UI_ScheduleDrawScreenCircle(cx, cy, r - border, r, z, bg_ring);

    const int32_t dz_r =
        (int32_t)roundf((float)r * g_Config.input.touch_dpad_deadzone);
    UI_ScheduleDrawScreenCircle(cx, cy, dz_r - border, dz_r, z, bg_ring);

    const int32_t thumb_r = (int32_t)roundf((float)r * M_DPAD_THUMB_RATIO);
    const int32_t tx = cx + (int32_t)roundf(m_DpadThumbX * (float)r);
    const int32_t ty = cy + (int32_t)roundf(m_DpadThumbY * (float)r);
    UI_ScheduleDrawScreenCircle(tx, ty, 0, thumb_r, z + 1, thumb_col);
}

static void M_ResetDpad(void)
{
    m_DpadActive = false;
    m_DpadFingerId = -1;
    m_DpadThumbX = 0.0f;
    m_DpadThumbY = 0.0f;
    Touch_SetPositionState(M_POS_DPAD_UP, false);
    Touch_SetPositionState(M_POS_DPAD_DOWN, false);
    Touch_SetPositionState(M_POS_DPAD_LEFT, false);
    Touch_SetPositionState(M_POS_DPAD_RIGHT, false);
}

static void M_UpdateDpadFromFinger(
    const M_TOUCH_BUTTON *const dpad, const float fx, const float fy)
{
    const float dx = fx - dpad->cx;
    const float dy = fy - dpad->cy;
    const float dist = sqrtf(dx * dx + dy * dy);
    const float r = dpad->radius;

    const float nx = dist > 0.0f ? dx / dist : 0.0f;
    const float ny = dist > 0.0f ? dy / dist : 0.0f;
    const float clamp =
        (dist < r * M_DPAD_THUMB_LIMIT) ? dist : r * M_DPAD_THUMB_LIMIT;
    m_DpadThumbX = (nx * clamp) / r;
    m_DpadThumbY = (ny * clamp) / r;

    if (dist < r * g_Config.input.touch_dpad_deadzone) {
        Touch_SetPositionState(M_POS_DPAD_UP, false);
        Touch_SetPositionState(M_POS_DPAD_DOWN, false);
        Touch_SetPositionState(M_POS_DPAD_LEFT, false);
        Touch_SetPositionState(M_POS_DPAD_RIGHT, false);
        return;
    }

    Touch_SetPositionState(M_POS_DPAD_UP, ny < -M_DPAD_DIR_THRESHOLD);
    Touch_SetPositionState(M_POS_DPAD_DOWN, ny > M_DPAD_DIR_THRESHOLD);
    Touch_SetPositionState(M_POS_DPAD_LEFT, nx < -M_DPAD_DIR_THRESHOLD);
    Touch_SetPositionState(M_POS_DPAD_RIGHT, nx > M_DPAD_DIR_THRESHOLD);
}

static M_TOUCH_BUTTON *M_FindDpad(void)
{
    for (int32_t i = 0; i < m_NumButtons; i++) {
        if (m_Buttons[i].is_dpad && m_Buttons[i].visible) {
            return &m_Buttons[i];
        }
    }
    return nullptr;
}

static bool M_IsInDpad(
    const M_TOUCH_BUTTON *const dpad, const float px, const float py)
{
    const float dx = px - dpad->cx;
    const float dy = py - dpad->cy;
    return dx * dx + dy * dy
        <= dpad->radius * dpad->radius * M_HIT_GENEROSITY * M_HIT_GENEROSITY;
}

static bool M_IsExtra(const M_TOUCH_BUTTON *const btn)
{
    return m_ButtonDefs[btn->def_index].extra_number != 0;
}

// The button whose edge is the nearest to a point, without the D-pad.
static const M_TOUCH_BUTTON *M_FindNearestButton(const float x, const float y)
{
    const M_TOUCH_BUTTON *result = nullptr;
    float min_dist = 0.0f;
    for (int32_t i = 0; i < m_NumButtons; i++) {
        const M_TOUCH_BUTTON *const btn = &m_Buttons[i];
        if (!btn->visible || btn->is_dpad) {
            continue;
        }
        const float dist = hypotf(x - btn->cx, y - btn->cy) - btn->radius;
        if (result == nullptr || dist < min_dist) {
            result = btn;
            min_dist = dist;
        }
    }
    return result;
}

static void M_SyncButtonStates(void)
{
    for (int32_t i = 0; i < m_NumButtons; i++) {
        M_TOUCH_BUTTON *btn = &m_Buttons[i];
        if (btn->is_dpad) {
            continue;
        }
        btn->active = false;
    }

    // Each active finger activates all buttons whose circle overlaps the
    // finger's contact circle (radius m_FingerRadius), allowing a single
    // finger to press two adjacent buttons at once. It presses an extra button
    // only alone, where that is the nearest one.
    for (int32_t f = 0; f < M_MAX_FINGERS; f++) {
        if (!m_Fingers[f].active || m_Fingers[f].lost) {
            continue;
        }
        if (m_DpadActive && m_Fingers[f].id == m_DpadFingerId) {
            continue;
        }
        const float fx = m_Fingers[f].x;
        const float fy = m_Fingers[f].y;
        const M_TOUCH_BUTTON *const nearest = M_FindNearestButton(fx, fy);
        for (int32_t i = 0; i < m_NumButtons; i++) {
            M_TOUCH_BUTTON *btn = &m_Buttons[i];
            if (!btn->visible || btn->is_dpad) {
                continue;
            }
            const float dx = fx - btn->cx;
            const float dy = fy - btn->cy;
            const float hit_r = btn->radius * M_HIT_GENEROSITY + m_FingerRadius;
            if (dx * dx + dy * dy <= hit_r * hit_r
                && (btn == nearest
                    || (!M_IsExtra(btn) && !M_IsExtra(nearest)))) {
                btn->active = true;
            }
        }
    }

    for (int32_t i = 0; i < m_NumButtons; i++) {
        M_TOUCH_BUTTON *btn = &m_Buttons[i];
        if (btn->is_dpad) {
            continue;
        }
        const int32_t pos = M_DEF_TO_POS(btn->def_index);
        Touch_SetPositionState(pos, btn->active);
    }
}

static M_FINGER_STATE *M_FindFinger(const SDL_FingerID id)
{
    for (int32_t i = 0; i < M_MAX_FINGERS; i++) {
        if (m_Fingers[i].active && m_Fingers[i].id == id) {
            return &m_Fingers[i];
        }
    }
    return nullptr;
}

static M_FINGER_STATE *M_AllocFinger(void)
{
    for (int32_t i = 0; i < M_MAX_FINGERS; i++) {
        if (!m_Fingers[i].active) {
            return &m_Fingers[i];
        }
    }
    return nullptr;
}

static int32_t M_HitTestPosition(const float px, const float py)
{
    M_TOUCH_BUTTON *dpad = M_FindDpad();
    if (dpad != nullptr && M_IsInDpad(dpad, px, py)) {
        const float dx = px - dpad->cx;
        const float dy = py - dpad->cy;
        if (fabsf(dy) > fabsf(dx)) {
            return dy < 0 ? M_POS_DPAD_UP : M_POS_DPAD_DOWN;
        } else {
            return dx < 0 ? M_POS_DPAD_LEFT : M_POS_DPAD_RIGHT;
        }
    }

    for (int32_t i = 0; i < m_NumButtons; i++) {
        M_TOUCH_BUTTON *btn = &m_Buttons[i];
        if (!btn->visible || btn->is_dpad) {
            continue;
        }
        const float dx = px - btn->cx;
        const float dy = py - btn->cy;
        const float hit_r = btn->radius * M_HIT_GENEROSITY;
        if (dx * dx + dy * dy <= hit_r * hit_r) {
            return M_DEF_TO_POS(btn->def_index);
        }
    }
    return -1;
}

static void M_HandleFingerDown(const SDL_TouchFingerEvent *const ev)
{
    const float px = ev->x * Viewport_GetWidth(VIEWPORT_WINDOW);
    const float py = ev->y * Viewport_GetHeight(VIEWPORT_WINDOW);

    // The window may have changed size since the last frame.
    M_ComputeButtonLayout();
    if (m_SelectionMode) {
        m_SelectionFingerCount++;
        const int32_t pos = M_HitTestPosition(px, py);
        if (pos >= 0) {
            m_SelectedPosition = pos;
        }
        return;
    }

    m_HasTap = m_AreTapsWanted;
    M_FINGER_STATE *finger = M_AllocFinger();
    if (finger == nullptr) {
        return;
    }
    finger->id = ev->fingerId;
    finger->x = px;
    finger->y = py;
    finger->active = true;
    finger->lost = false;

    M_TOUCH_BUTTON *dpad = M_FindDpad();
    if (dpad != nullptr && !m_DpadActive && M_IsInDpad(dpad, px, py)) {
        m_DpadActive = true;
        m_DpadFingerId = ev->fingerId;
        M_UpdateDpadFromFinger(dpad, px, py);
    }

    M_SyncButtonStates();
}

static void M_HandleFingerMotion(const SDL_TouchFingerEvent *const ev)
{
    if (m_SelectionMode) {
        return;
    }

    const float px = ev->x * Viewport_GetWidth(VIEWPORT_WINDOW);
    const float py = ev->y * Viewport_GetHeight(VIEWPORT_WINDOW);

    M_FINGER_STATE *finger = M_FindFinger(ev->fingerId);
    if (finger == nullptr) {
        return;
    }
    finger->x = px;
    finger->y = py;
    finger->lost = false;

    if (m_DpadActive && ev->fingerId == m_DpadFingerId) {
        M_TOUCH_BUTTON *dpad = M_FindDpad();
        if (dpad != nullptr) {
            M_UpdateDpadFromFinger(dpad, px, py);
        }
    }

    M_SyncButtonStates();
}

static void M_HandleFingerUp(const SDL_TouchFingerEvent *const ev)
{
    if (m_SelectionMode) {
        if (m_SelectionFingerCount > 0) {
            m_SelectionFingerCount--;
        }
        return;
    }

    M_FINGER_STATE *finger = M_FindFinger(ev->fingerId);
    if (finger != nullptr) {
        finger->active = false;
    }

    if (m_DpadActive && ev->fingerId == m_DpadFingerId) {
        M_ResetDpad();
    }

    M_SyncButtonStates();
}

static void M_ApplyConfig(void)
{
    if (Config_IsFirstRun() && Touch_HasHardwareSupport()) {
        CONFIG_SET(g_Config.input.enable_touch_controls, true);
    }
    TouchOverlay_SetVisible(g_Config.input.enable_touch_controls);
}

static void M_DrawControls(const float opacity)
{
    const int32_t z = 0;

    UI_BeginLayer(UI_LAYER_INTERFACE);
    M_DrawDpad(z, opacity);
    for (int32_t i = 0; i < m_NumButtons; i++) {
        if (!m_Buttons[i].is_dpad) {
            M_DrawButton(&m_Buttons[i], z, opacity);
        }
    }
    UI_EndLayer(UI_LAYER_INTERFACE);
}

// Draws the controls over the finished picture and the bars around it. The
// fades are part of the picture, so the controls take on how dark those are.
static void M_DrawControlsOverWindow(void)
{
    const float opacity =
        g_Config.input.touch_opacity * UI_GetInterfaceVisibility();
    UI_ClearDraw();
    if (!m_Visible || opacity <= 0.0f) {
        return;
    }
    M_DrawControls(opacity);
    Output_SetOrthoSpace(VIEWPORT_WINDOW);
    UI_Draw();
    Output_Flush();
    Output_SetOrthoSpace(VIEWPORT_UI);
}

bool TouchOverlay_HasAnyFingerDown(void)
{
    if (m_SelectionMode) {
        return m_SelectionFingerCount > 0;
    }
    for (int32_t i = 0; i < M_MAX_FINGERS; i++) {
        if (m_Fingers[i].active) {
            return true;
        }
    }
    return false;
}

void TouchOverlay_SetTapsWanted(const bool wanted)
{
    m_AreTapsWanted = wanted;
    m_HasTap = false;
}

bool TouchOverlay_TakeTap(void)
{
    const bool result = m_HasTap;
    m_HasTap = false;
    return result;
}

void TouchOverlay_Init(void)
{
    m_Visible = false;
    m_NumButtons = 0;
    m_DpadActive = false;
    m_DpadFingerId = -1;
    m_DpadThumbX = 0.0f;
    m_DpadThumbY = 0.0f;
    m_FingerRadius = 0.0f;
    m_BorderThickness = 0.0f;
    memset(m_Fingers, 0, sizeof(m_Fingers));
}

void TouchOverlay_Shutdown(void)
{
    m_Visible = false;
    m_NumButtons = 0;
}

void TouchOverlay_SetVisible(const bool visible)
{
    m_Visible = visible;
    if (!visible) {
        M_ResetDpad();
        for (int32_t i = 0; i < m_NumButtons; i++) {
            if (!m_Buttons[i].is_dpad) {
                Touch_SetPositionState(
                    M_DEF_TO_POS(m_Buttons[i].def_index), false);
            }
            m_Buttons[i].active = false;
        }
        memset(m_Fingers, 0, sizeof(m_Fingers));
    }
}

bool TouchOverlay_IsVisible(void)
{
    return m_Visible;
}

float TouchOverlay_GetTopCenterBottom(void)
{
    if (!m_Visible || g_Config.input.touch_opacity <= 0.0f) {
        return 0.0f;
    }
    const int32_t vw = Viewport_GetWidth(VIEWPORT_WINDOW);
    const int32_t vh = Viewport_GetHeight(VIEWPORT_WINDOW);
    const float ref = MIN(vw, vh) * M_GetFit(vw, vh).btn_scale;
    float result = 0.0f;
    for (int32_t i = 0; i < M_NUM_BUTTON_DEFS; i++) {
        const M_TOUCH_BUTTON_DEF *const def = &m_ButtonDefs[i];
        if (def->anchor == M_ANCHOR_TOP_CENTER && M_IsDefEnabled(def)) {
            result = MAX(result, (def->offset_y + def->radius) * ref);
        }
    }
    return result;
}

void TouchOverlay_Draw(void)
{
    if (!m_Visible) {
        return;
    }
    M_ComputeButtonLayout();
    if (m_NumButtons == 0) {
        return;
    }
    M_SyncButtonStates();

    // The interface is drawn inside the bars, so where there are any, the
    // controls wait until the picture is in the window.
    if (Viewport_HasBars()) {
        TRX_GL_Renderer_DrawOverWindow(M_DrawControlsOverWindow);
    } else {
        M_DrawControls(g_Config.input.touch_opacity);
    }
}

bool TouchOverlay_ProcessEvent(const SDL_Event *const event)
{
    if (!m_Visible) {
        return false;
    }

    switch (event->type) {
    case SDL_FINGERDOWN:
        M_HandleFingerDown(&event->tfinger);
        return true;
    case SDL_FINGERMOTION:
        M_HandleFingerMotion(&event->tfinger);
        return true;
    case SDL_FINGERUP:
        M_HandleFingerUp(&event->tfinger);
        return true;
    default:
        return false;
    }
}

int32_t TouchOverlay_GetPositionCount(void)
{
    return M_NUM_POSITIONS;
}

int32_t TouchOverlay_GetExtraPosition(const int32_t index)
{
    for (int32_t i = 0; i < M_NUM_BUTTON_DEFS; i++) {
        if (m_ButtonDefs[i].extra_number == index + 1) {
            return M_DEF_TO_POS(i);
        }
    }
    return -1;
}

INPUT_ROLE TouchOverlay_GetPositionDefaultRole(const int32_t position)
{
    if (position < 0 || position >= M_NUM_POSITIONS) {
        return (INPUT_ROLE)-1;
    }
    switch (position) {
    case M_POS_DPAD_UP:
        return INPUT_ROLE_UP;
    case M_POS_DPAD_DOWN:
        return INPUT_ROLE_DOWN;
    case M_POS_DPAD_LEFT:
        return INPUT_ROLE_LEFT;
    case M_POS_DPAD_RIGHT:
        return INPUT_ROLE_RIGHT;
    default: {
        const int32_t def_idx = M_POS_TO_DEF(position);
        if (def_idx >= 1 && def_idx < M_NUM_BUTTON_DEFS) {
            return m_ButtonDefs[def_idx].role;
        }
        return (INPUT_ROLE)-1;
    }
    }
}

void TouchOverlay_EnterSelectionMode(void)
{
    m_SelectionMode = true;
    m_SelectedPosition = -1;
    m_SelectionFingerCount = 0;
    m_WasVisibleBeforeSelection = m_Visible;
    m_Visible = true;
    M_ComputeButtonLayout();
}

void TouchOverlay_ExitSelectionMode(void)
{
    m_SelectionMode = false;
    m_SelectedPosition = -1;
    m_Visible = m_WasVisibleBeforeSelection;
}

int32_t TouchOverlay_GetSelectedPosition(void)
{
    const int32_t pos = m_SelectedPosition;
    m_SelectedPosition = -1;
    return pos;
}

REGISTER_SUBSYSTEM(.apply_config = M_ApplyConfig)
