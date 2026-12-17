#pragma once
// > MODULE: KEYBOARD
// An on-screen keyboard for touch screens and handhelds (Steam Deck mode): it
// shows while a control has the keyboard (an input, the editor, a terminal),
// see-through, at the bottom, or at the top when the field is down there.
// Typing on a real keyboard puts it away until the next click.
//
// Made to move to ImKairos: it only needs raylib, the GUI's focus, theme and
// font, and _keyboard_input.h; nothing here knows the IDE. Each frame:
//
//   KC_KeyboardBegin();                before anything reads the input
//   ...the GUI's frame, KC_KeyboardField() for the fields that know their shape
//   KC_KeyboardDraw(enabled);          after it: shown or not, where, its picture
//   KC_KeyboardPresent(0.75f);         on the screen, under the cursor
#include "_keyboard_input.h"

// > INDEX
void        KC_KeyboardBegin(void);
void        KC_KeyboardField(const void *owner, Rectangle shape);   // Where the field of `owner` is: not to cover it
void        KC_KeyboardDraw(bool enabled);
void        KC_KeyboardPresent(float opacity);
void        KC_KeyboardUnload(void);
bool        KC_KeyboardShown(void);
Rectangle   KC_KeyboardShape(void);
Rectangle   KC_KeyboardKeyShape(const char *label);     // A key of the layer shown, on the screen

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL
#define KC_KEYBOARD_ROWS    5
#define KC_KEYBOARD_KEYS    12          // At most, in a row
#define KC_KEYBOARD_UNITS   12.0f       // Every row is this wide
#define KC_KEYBOARD_MAX_W   1200.0f
#define KC_KEYBOARD_KEY_H   52.0f       // A thumb on a 7 inch screen
#define KC_KEYBOARD_DELAY   0.4         // Seconds held before a key repeats
#define KC_KEYBOARD_REPEAT  0.06

typedef enum {
    EKC_Key_Char,       // Types its character
    EKC_Key_Press,      // A key: Enter, an arrow... (these repeat)
    EKC_Key_Shift,      // The next key; twice locks it; again, off
    EKC_Key_Ctrl,       // With the next key
    EKC_Key_Accent,     // On the next vowel
    EKC_Key_Layer,      // Letters or symbols
    EKC_Key_Move,       // Top or bottom
    EKC_Key_Hide
} EKC_KeyKind;

typedef struct {
    const char  *label;
    EKC_KeyKind kind;
    int         code;       // The character or raylib's key
    float       width;      // Units
} KC_Key;

#define KC_K(text, character)   { text, EKC_Key_Char, character, 1 }
#define KC_P(text, key)         { text, EKC_Key_Press, key, 1 }
#define KC_KEYS_DIGITS \
    { KC_P("Esc", KEY_ESCAPE), KC_K("1", '1'), KC_K("2", '2'), KC_K("3", '3'), KC_K("4", '4'), KC_K("5", '5'), \
      KC_K("6", '6'), KC_K("7", '7'), KC_K("8", '8'), KC_K("9", '9'), KC_K("0", '0'), KC_P("Erase", KEY_BACKSPACE) }
#define KC_KEYS_BOTTOM(layer) \
    { { layer, EKC_Key_Layer, 0, 1.5f }, { "Hide", EKC_Key_Hide, 0, 1.25f }, { "Move", EKC_Key_Move, 0, 1.25f }, \
      { "Space", EKC_Key_Char, ' ', 5 }, KC_P("Left", KEY_LEFT), KC_P("Down", KEY_DOWN), KC_P("Right", KEY_RIGHT) }

// Spanish and English: ñ in its place, the accent before its vowel
static const KC_Key KC_KEYBOARD[2][KC_KEYBOARD_ROWS][KC_KEYBOARD_KEYS] = {
    {
        KC_KEYS_DIGITS,
        { KC_P("Tab", KEY_TAB), KC_K("q", 'q'), KC_K("w", 'w'), KC_K("e", 'e'), KC_K("r", 'r'), KC_K("t", 't'),
          KC_K("y", 'y'), KC_K("u", 'u'), KC_K("i", 'i'), KC_K("o", 'o'), KC_K("p", 'p'), { "´", EKC_Key_Accent, 0, 1 } },
        { { "Ctrl", EKC_Key_Ctrl, 0, 1 }, KC_K("a", 'a'), KC_K("s", 's'), KC_K("d", 'd'), KC_K("f", 'f'), KC_K("g", 'g'),
          KC_K("h", 'h'), KC_K("j", 'j'), KC_K("k", 'k'), KC_K("l", 'l'), KC_K("ñ", 0xF1), KC_P("Enter", KEY_ENTER) },
        { { "Shift", EKC_Key_Shift, 0, 1 }, KC_K("z", 'z'), KC_K("x", 'x'), KC_K("c", 'c'), KC_K("v", 'v'), KC_K("b", 'b'),
          KC_K("n", 'n'), KC_K("m", 'm'), KC_K(",", ','), KC_K(".", '.'), KC_P("Up", KEY_UP), KC_K("?", '?') },
        KC_KEYS_BOTTOM("#+="),
    },
    {
        KC_KEYS_DIGITS,
        { KC_P("Tab", KEY_TAB), KC_K("!", '!'), KC_K("@", '@'), KC_K("#", '#'), KC_K("$", '$'), KC_K("%", '%'),
          KC_K("&", '&'), KC_K("/", '/'), KC_K("(", '('), KC_K(")", ')'), KC_K("=", '='), KC_K("^", '^') },
        { { "Ctrl", EKC_Key_Ctrl, 0, 1 }, KC_K("-", '-'), KC_K("_", '_'), KC_K("+", '+'), KC_K("*", '*'), KC_K("\"", '"'),
          KC_K("'", '\''), KC_K(":", ':'), KC_K(";", ';'), KC_K("¿", 0xBF), KC_K("¡", 0xA1), KC_P("Enter", KEY_ENTER) },
        { { "Shift", EKC_Key_Shift, 0, 1 }, KC_K("[", '['), KC_K("]", ']'), KC_K("{", '{'), KC_K("}", '}'), KC_K("<", '<'),
          KC_K(">", '>'), KC_K("\\", '\\'), KC_K("|", '|'), KC_K("`", '`'), KC_P("Up", KEY_UP), KC_K("~", '~') },
        KC_KEYS_BOTTOM("abc"),
    },
};

typedef struct {
    bool            shown;
    Rectangle       shape;          // On the screen
    RenderTexture2D picture;
    int             layer;          // 0 letters, 1 symbols
    int             shift;          // 0 off, 1 the next key, 2 locked
    bool            ctrl, accent;
    bool            hidden;         // Put away with Hide, until the next click
    bool            moved;          // To the other side, with Move
    const KC_Key    *held;          // The key under the finger
    double          repeat_at;
    bool            pressed_here;   // The button went down on the keyboard
    bool            pressed_out;    // or out of it: a drag over it is not the keyboard's
    // What is written: the focused control and where it is
    const void      *focus, *field_owner;
    Rectangle       field;
    bool            clicked;        // A click out of it since the last KC_KeyboardDraw
} KC_KeyboardState;

static KC_KeyboardState KC_KB;

bool        KC_KeyboardShown(void)  { return KC_KB.shown; }
Rectangle   KC_KeyboardShape(void)  { return KC_KB.shape; }

// > KEYS
static int KC_KeyboardCount(int row)
{
    int count = 0;
    while (count < KC_KEYBOARD_KEYS && KC_KEYBOARD[KC_KB.layer][row][count].label != NULL) count++;
    return count;
}

// The shape of a key in the keyboard's own pixels
static Rectangle KC_KeyboardCell(int row, int column)
{
    const KC_Key *keys = KC_KEYBOARD[KC_KB.layer][row];
    float unit = KC_KB.shape.width / KC_KEYBOARD_UNITS, height = floorf(KC_KB.shape.height / KC_KEYBOARD_ROWS), x = 0;
    for (int i = 0; i < column; i++) x += keys[i].width;
    float left = floorf(x * unit), right = floorf((x + keys[column].width) * unit);
    return (Rectangle){ left, row * height, right - left, height };
}

static const KC_Key *KC_KeyboardKeyAt(Vector2 mouse)
{
    Vector2 at = { mouse.x - KC_KB.shape.x, mouse.y - KC_KB.shape.y };
    for (int row = 0; row < KC_KEYBOARD_ROWS; row++)
        for (int i = 0; i < KC_KeyboardCount(row); i++)
            if (CheckCollisionPointRec(at, KC_KeyboardCell(row, i))) return &KC_KEYBOARD[KC_KB.layer][row][i];
    return NULL;
}

Rectangle KC_KeyboardKeyShape(const char *label)
{
    for (int row = 0; row < KC_KEYBOARD_ROWS; row++)
        for (int i = 0; i < KC_KeyboardCount(row); i++) {
            if (strcmp(KC_KEYBOARD[KC_KB.layer][row][i].label, label) != 0) continue;
            Rectangle cell = KC_KeyboardCell(row, i);
            return (Rectangle){ KC_KB.shape.x + cell.x, KC_KB.shape.y + cell.y, cell.width, cell.height };
        }
    return (Rectangle){ 0 };
}

// What a character key types now: with the accent and Shift (Latin-1: the
// capitals of its letters are 32 before, as in ASCII)
static int KC_KeyboardCharOf(const KC_Key *key)
{
    static const int plain[5] = { 'a', 'e', 'i', 'o', 'u' }, accented[5] = { 0xE1, 0xE9, 0xED, 0xF3, 0xFA };
    int code = key->code;
    for (int i = 0; KC_KB.accent && i < 5; i++)
        if (code == plain[i]) { code = accented[i]; break; }
    bool letter = (code >= 'a' && code <= 'z') || (code >= 0xE0 && code <= 0xFE);
    return KC_KB.shift && letter ? code - 32 : code;
}

// With Ctrl a character key is its raylib key, as a real keyboard gives it
static int KC_KeyboardKeyOf(int code)
{
    if (code >= 'a' && code <= 'z') return KEY_A + code - 'a';
    if (code >= '0' && code <= '9') return KEY_ZERO + code - '0';
    switch (code) {
    case ' ':   return KEY_SPACE;
    case '-':   return KEY_MINUS;
    case '+':
    case '=':   return KEY_EQUAL;
    case '/':   return KEY_SLASH;
    case '[':   return KEY_LEFT_BRACKET;
    case ']':   return KEY_RIGHT_BRACKET;
    case '\\':  return KEY_BACKSLASH;
    case '`':   return KEY_GRAVE;
    default:    return 0;
    }
}

static void KC_KeyboardPress(const KC_Key *key)
{
    switch (key->kind) {
    case EKC_Key_Shift:     KC_KB.shift = (KC_KB.shift + 1) % 3;    return;
    case EKC_Key_Ctrl:      KC_KB.ctrl = !KC_KB.ctrl;               return;
    case EKC_Key_Accent:    KC_KB.accent = !KC_KB.accent;           return;
    case EKC_Key_Layer:     KC_KB.layer = !KC_KB.layer;             return;
    case EKC_Key_Move:      KC_KB.moved = !KC_KB.moved;             return;
    case EKC_Key_Hide:      KC_KB.hidden = true; KC_KB.moved = false;   return;
    case EKC_Key_Press:
        KC_KEYS.key = key->code;
        break;
    case EKC_Key_Char:
        if (KC_KB.ctrl) KC_KEYS.key = KC_KeyboardKeyOf(key->code);
        else            KC_KEYS.character = KC_KeyboardCharOf(key);
        break;
    }
    if (KC_KEYS.key != 0) {
        KC_KEYS.ctrl    = KC_KB.ctrl;
        KC_KEYS.shift   = KC_KB.shift > 0;
    }
    if (KC_KB.shift == 1) KC_KB.shift = 0;
    KC_KB.ctrl = KC_KB.accent = false;
}
// < KEYS

// > FRAME
void KC_KeyboardBegin(void)
{
    KC_KEYS.character = KC_KEYS.key = 0;
    KC_KEYS.ctrl = KC_KEYS.shift = false;
    Vector2 mouse   = GetMousePosition();
    bool over       = KC_KB.shown && CheckCollisionPointRec(mouse, KC_KB.shape);
    bool pressed    = KC_RawMousePressed(), down = KC_RawMouseDown();
    if (pressed) {
        KC_KB.pressed_here  = over;
        KC_KB.pressed_out   = !over;
    }
    // The frame the button goes up is still of who had it
    KC_KEYS.captured = KC_KB.pressed_here || (over && !KC_KB.pressed_out);
    if (!down && !pressed) KC_KB.pressed_here = KC_KB.pressed_out = false;

    if (pressed && !over) {
        KC_KB.hidden        = false;
        KC_KEYS.physical    = false;
        KC_KB.clicked       = true;
        KC_KB.field         = (Rectangle){ mouse.x, mouse.y, 1, 1 };
    } else if (pressed) {
        KC_KB.held      = KC_KeyboardKeyAt(mouse);
        KC_KB.repeat_at = GetTime() + KC_KEYBOARD_DELAY;
        if (KC_KB.held != NULL) KC_KeyboardPress(KC_KB.held);
    } else if (!down) {
        KC_KB.held = NULL;
    } else if (KC_KB.held != NULL && KC_KB.held->kind == EKC_Key_Press && GetTime() >= KC_KB.repeat_at && KC_KeyboardKeyAt(mouse) == KC_KB.held) {
        KC_KB.repeat_at = GetTime() + KC_KEYBOARD_REPEAT;
        KC_KeyboardPress(KC_KB.held);
    }
}

void KC_KeyboardField(const void *owner, Rectangle shape)
{
    if (owner == NULL || GUI_CTX.temp->control_focus_ptr != owner) return;
    KC_KB.field         = shape;
    KC_KB.field_owner   = owner;
}

static Rectangle KC_KeyboardPlace(void)
{
    float screen_w = (float)GetScreenWidth(), screen_h = (float)GetScreenHeight();
    float width  = fminf(screen_w, KC_KEYBOARD_MAX_W);
    float height = floorf(fminf(KC_KEYBOARD_KEY_H, screen_h * 0.45f / KC_KEYBOARD_ROWS)) * KC_KEYBOARD_ROWS;
    Rectangle bottom = { floorf((screen_w - width) / 2), screen_h - height, width, height }, top = bottom;
    top.y = 0;
    Rectangle at_bottom = GetCollisionRec(KC_KB.field, bottom), at_top = GetCollisionRec(KC_KB.field, top);
    bool up = at_bottom.width * at_bottom.height > at_top.width * at_top.height;
    return up != KC_KB.moved ? top : bottom;
}

static void KC_KeyboardDrawKey(const KC_Key *key, Rectangle cell)
{
    bool on = key == KC_KB.held || (key->kind == EKC_Key_Shift && KC_KB.shift) || (key->kind == EKC_Key_Ctrl && KC_KB.ctrl)
           || (key->kind == EKC_Key_Accent && KC_KB.accent);
    bool enter = key->code == KEY_ENTER;
    bool character = key->kind == EKC_Key_Char && key->code != ' ';
    Color fill = on     ? GUI_GetThemeColors(EGUI_ThemeColor_KairosOrange).bg_color_1
               : enter  ? GUI_GetThemeColors(EGUI_ThemeColor_KairosGreen).bg_color_1
               : key->kind == EKC_Key_Char ? (Color){ 62, 62, 70, 255 } : (Color){ 34, 34, 38, 255 };
    DrawRectangleRec(cell, fill);
    GUI_DrawBorders(cell, (Color){ 104, 104, 114, 255 }, (Color){ 16, 16, 18, 255 }, 2, false);
    char label[8];
    const char *text = key->kind == EKC_Key_Shift && KC_KB.shift == 2 ? "SHIFT" : key->label;
    if (character) {
        int size = 0;
        const char *utf8 = CodepointToUTF8(KC_KeyboardCharOf(key), &size);
        snprintf(label, sizeof(label), "%.*s", size, utf8);
        text = label;
    }
    Font font       = GUI_GetFontAsset(GUI_GetFont());
    float size      = (float)font.baseSize * (character ? 1.5f : 1.0f);
    Vector2 measure = MeasureTextEx(font, text, size, 0);
    DrawTextEx(font, text, (Vector2){ floorf(cell.x + (cell.width - measure.x) / 2), floorf(cell.y + (cell.height - measure.y) / 2) }, size, 0, RAYWHITE);
}

void KC_KeyboardDraw(bool enabled)
{
    const void *focus = GUI_CTX.temp->control_focus_ptr;
    if (focus != KC_KB.focus) {
        // Another field: its place is the one it gave, or the click on it
        if (KC_KB.field_owner != focus && !KC_KB.clicked) KC_KB.field = (Rectangle){ 0 };
        KC_KB.hidden    = KC_KB.moved = KC_KB.ctrl = KC_KB.accent = false;
        KC_KB.shift     = KC_KB.layer = 0;
        KC_KB.focus     = focus;
        KC_KEYS.physical = false;       // A key typed in the field before (Steam's Space, its keyboard) does not hide it in this one
    }
    KC_KB.clicked   = false;
    KC_KB.shown     = enabled && focus != NULL && !KC_KB.hidden && !KC_KEYS.physical;
    if (!KC_KB.shown) return;
    KC_KB.shape = KC_KeyboardPlace();
    if (KC_KEYS.captured) GUI_CTX.temp->cursor = EGUI_Cursor_Default;
    int width = (int)KC_KB.shape.width, height = (int)KC_KB.shape.height;
    if (!IsRenderTextureValid(KC_KB.picture) || KC_KB.picture.texture.width != width || KC_KB.picture.texture.height != height) {
        KC_KeyboardUnload();
        KC_KB.picture = LoadRenderTexture(width, height);
    }
    BeginTextureMode(KC_KB.picture);
        ClearBackground((Color){ 16, 16, 18, 255 });
        // As GUI_BeginDraw: the text's soft edges keep the picture opaque
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        for (int row = 0; row < KC_KEYBOARD_ROWS; row++)
            for (int i = 0; i < KC_KeyboardCount(row); i++)
                KC_KeyboardDrawKey(&KC_KEYBOARD[KC_KB.layer][row][i], KC_KeyboardCell(row, i));
        EndBlendMode();
    EndTextureMode();
}

void KC_KeyboardPresent(float opacity)
{
    if (!KC_KB.shown) return;
    Rectangle source = { 0, 0, KC_KB.shape.width, -KC_KB.shape.height };
    DrawTextureRec(KC_KB.picture.texture, source, (Vector2){ KC_KB.shape.x, KC_KB.shape.y }, Fade(WHITE, opacity));
}

void KC_KeyboardUnload(void)
{
    if (IsRenderTextureValid(KC_KB.picture)) UnloadRenderTexture(KC_KB.picture);
    KC_KB.picture = (RenderTexture2D){ 0 };
}
// < FRAME
#endif
// < MODULE: KEYBOARD
