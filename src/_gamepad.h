#pragma once
// > MODULE: GAMEPAD
// What stands between a gamepad and the IDE, read from the system: the input
// devices of /proc/bus/input/devices and how the IDE was started. On a Steam
// Deck, Steam Input takes the controller and gives the programs a virtual one
// (28de:11ff); a program Steam did not start gets Steam's Desktop layout, which
// turns the buttons into keys and clicks (A Enter, B Esc, X Steam's own
// keyboard, Y Space, L1 Ctrl, R1 Alt, R2 a click). Only what is there: nothing
// is guessed beyond it.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool    deck;           // The Steam Deck's own controller (28de:1205)
    bool    steam_input;    // Steam Input's virtual gamepad: Steam is in the middle
    bool    by_steam;       // Started by Steam (SteamGameId): its layout for this game, not the Desktop one
} KC_Gamepad;

// > INDEX
void    KC_GamepadParse(const char *devices, const char *steam_game, KC_Gamepad *out);
void    KC_GamepadProbe(KC_Gamepad *out);       // This system, now
bool    KC_GamepadDesktopLayout(const KC_Gamepad *pad);     // R1 is Alt, X opens Steam's keyboard

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// `devices`: the text of /proc/bus/input/devices, a block per device whose
// "I:" line has its Vendor and Product
void KC_GamepadParse(const char *devices, const char *steam_game, KC_Gamepad *out)
{
    *out = (KC_Gamepad){ .by_steam = steam_game != NULL && steam_game[0] != '\0' && strcmp(steam_game, "0") != 0 };
    const char *line = devices;
    while (line != NULL && *line != '\0') {
        unsigned vendor = 0, product = 0;
        if (sscanf(line, "I: Bus=%*x Vendor=%x Product=%x", &vendor, &product) == 2 && vendor == 0x28de) {
            if (product == 0x1205) out->deck = true;
            if (product == 0x11ff) out->steam_input = true;
        }
        line = strchr(line, '\n');
        if (line != NULL) line++;
    }
}

void KC_GamepadProbe(KC_Gamepad *out)
{
    char text[32768];
    size_t length = 0;
    FILE *file = fopen("/proc/bus/input/devices", "r");
    if (file != NULL) {
        length = fread(text, 1, sizeof(text) - 1, file);
        fclose(file);
    }
    text[length] = '\0';
    const char *game = getenv("SteamGameId");
    KC_GamepadParse(text, game != NULL ? game : getenv("SteamAppId"), out);
}

bool KC_GamepadDesktopLayout(const KC_Gamepad *pad)
{
    return pad->steam_input && !pad->by_steam;
}
#endif
// < MODULE: GAMEPAD
