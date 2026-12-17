#pragma once
// > MODULE: KEYBOARD INPUT
// The input side of the on-screen keyboard (_keyboard.h). It stands between
// raylib and the GUI: what its keys type is read by every control through
// raylib's own functions, and a press on it never reaches what is under it
// (so the field being written keeps the focus).
//
// Include it BEFORE global.h and gui.h (rayext reads keys too): from here on,
// the names of those raylib functions are the ones below. In ImKairos it would
// be the same, called directly. Nothing here knows the IDE.
#include <raylib.h>
#include <stdbool.h>

typedef struct {
    int     character;              // Typed this frame, 0 none (or already read)
    int     key;                    // Pressed this frame, 0 none
    bool    ctrl, shift;            // Held with it
    bool    captured;               // The mouse is the keyboard's this frame
    bool    physical;               // A real keyboard typed: the one on screen is not needed
} KC_KeysInput;

static KC_KeysInput KC_KEYS;

// > RAYLIB, AS IT IS
// What the keyboard itself reads
static inline bool KC_RawMousePressed(void)     { return IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
static inline bool KC_RawMouseDown(void)        { return IsMouseButtonDown(MOUSE_BUTTON_LEFT); }
// < RAYLIB, AS IT IS

// > RAYLIB AND THE KEYBOARD
static inline int KC_InGetCharPressed(void)
{
    if (KC_KEYS.character != 0) {
        int character = KC_KEYS.character;
        KC_KEYS.character = 0;
        return character;
    }
    int codepoint = GetCharPressed();
    if (codepoint > 0) KC_KEYS.physical = true;
    return codepoint;
}

static inline bool KC_InIsKeyPressed(int key)
{
    return (KC_KEYS.key != 0 && KC_KEYS.key == key) || IsKeyPressed(key);
}

static inline bool KC_InIsKeyDown(int key)
{
    if (KC_KEYS.ctrl && key == KEY_LEFT_CONTROL) return true;
    if (KC_KEYS.shift && key == KEY_LEFT_SHIFT)  return true;
    return IsKeyDown(key);
}

static inline bool KC_InIsMouseButtonPressed(int button)    { return !KC_KEYS.captured && IsMouseButtonPressed(button); }
static inline bool KC_InIsMouseButtonDown(int button)       { return !KC_KEYS.captured && IsMouseButtonDown(button); }
static inline bool KC_InIsMouseButtonReleased(int button)   { return !KC_KEYS.captured && IsMouseButtonReleased(button); }
static inline float KC_InGetMouseWheelMove(void)            { return KC_KEYS.captured ? 0 : GetMouseWheelMove(); }

#define GetCharPressed          KC_InGetCharPressed
#define IsKeyPressed            KC_InIsKeyPressed
#define IsKeyDown               KC_InIsKeyDown
#define IsMouseButtonPressed    KC_InIsMouseButtonPressed
#define IsMouseButtonDown       KC_InIsMouseButtonDown
#define IsMouseButtonReleased   KC_InIsMouseButtonReleased
#define GetMouseWheelMove       KC_InGetMouseWheelMove
// < RAYLIB AND THE KEYBOARD
// < MODULE: KEYBOARD INPUT
