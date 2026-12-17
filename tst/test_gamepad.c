// What stands between a gamepad and the IDE (_gamepad.h): a Steam Deck's
// devices, with Steam and without it, and this machine's
#define IMPLEMENT_ALL 1
#include "_gamepad.h"

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

// As /proc/bus/input/devices on a Steam Deck in Desktop mode, Steam running
static const char DECK_WITH_STEAM[] =
    "I: Bus=0011 Vendor=0001 Product=0001 Version=ab83\n"
    "N: Name=\"AT Translated Set 2 keyboard\"\n\n"
    "I: Bus=0003 Vendor=28de Product=1205 Version=0111\n"
    "N: Name=\"Valve Software Steam Deck Controller\"\n"
    "S: Sysfs=/devices/pci0000:00/0000:00:08.1/0000:04:00.4/usb3/3-3/3-3:1.0/0003:28DE:1205.0001/input/input7\n\n"
    "I: Bus=0003 Vendor=28de Product=11ff Version=0001\n"
    "N: Name=\"Microsoft X-Box 360 pad 0\"\n"
    "S: Sysfs=/devices/virtual/input/input26\n"
    "H: Handlers=event10 js0";      // The last line without its newline

int main(void)
{
    KC_Gamepad pad;
    KC_GamepadParse(DECK_WITH_STEAM, NULL, &pad);
    CHECK(pad.deck && pad.steam_input && !pad.by_steam && KC_GamepadDesktopLayout(&pad));
    KC_GamepadParse(DECK_WITH_STEAM, "12345", &pad);
    CHECK(pad.by_steam && !KC_GamepadDesktopLayout(&pad));      // Started by Steam: its layout for the game
    KC_GamepadParse(DECK_WITH_STEAM, "0", &pad);
    CHECK(!pad.by_steam);
    // Steam closed: the controller alone, nobody in the middle
    char alone[sizeof(DECK_WITH_STEAM)];
    snprintf(alone, sizeof(alone), "%s", DECK_WITH_STEAM);
    *strstr(alone, "Product=11ff") = '\0';
    KC_GamepadParse(alone, NULL, &pad);
    CHECK(pad.deck && !pad.steam_input && !KC_GamepadDesktopLayout(&pad));
    KC_GamepadParse("", NULL, &pad);
    CHECK(!pad.deck && !pad.steam_input);
    KC_GamepadProbe(&pad);      // This machine's: whatever it has, it reads
    if (failures > 0) return 1;
    printf("gamepad tests passed\n");
    return 0;
}
