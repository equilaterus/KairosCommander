#pragma once
// > MODULE: UI DESK
// The frame of the IDE: the Orbital or Cockpit view (_ui_space.h) on the
// whole window, the ImKairos windows over it (Project, Editor, Terminal,
// Diff, New ship), the shortcuts, and the docking of the three main windows.
//
// Docking is ImKairos's (_dock.h): a layout of three slots, the left column
// and the right one split in two, sized from the workspace. Dragging a title
// undocks the window; dropping it on a slot's target docks it there (a window
// already there swaps), Shift moves without docking; dragging the edge
// between two slots resizes them. The workspace keeps each window's slot,
// its floating shape and the slots' sizes.
#include <dlfcn.h>
#include "_ui_space.h"
#include "_ui_check.h"

// > INDEX
Rectangle KC_DeskLimits(void);
void    KC_DeskOpenWindow(EKC_Win win);
void    KC_DeskOpenLauncher(bool show);
void    KC_DeskOpenRecent(void);                // The Recent projects window, under File
void    KC_DeskShowProject(const char *path);
void    KC_DeskToggleGuiFont(void);
void    KC_DeskSetupLook(GUI_Setup *setup);
void    KC_DeskSetupLayout(void);
void    KC_DeskApplyLayout(void);
void    KC_DeskDockAll(void);
void    KC_DeskResetLayout(void);               // Its three columns at their first sizes, all docked
void    KC_DeskFitCockpits(void);               // A cockpit alone takes both columns
void    KC_DeskCapture(void);
void    KC_DeskShortcuts(void);
void    KC_DeskFrame(GUI_State *state, bool update);
// The tray at the bottom of the screen: a button per window minimized with its
// menu's Minimize, in the order they went; a click brings it back up
int     KC_DeskTrayCount(void);
Rectangle KC_DeskTrayButton(int id);            // Where window id's button was drawn last; empty if none
void    KC_DeskMinimize(int id);                // As its menu's Minimize: into the tray
// Across a restart: the ships whose Claude Code runs, "id:cockpit shown," each,
// the selected one last; the same ships resumed, their cockpits open again
void    KC_DeskAwakeShips(char *out, size_t size);
void    KC_DeskWakeShips(const char *ships);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_WIN_TITLES[EKC_Win_Count] = { "Project", "Editor", "Terminal" };
static void (*KC_WIN_CONTENTS[EKC_Win_Count])(GUI_Window *) = { KC_ExplorerContents, KC_EditorContents, KC_TerminalContents };

// ImKairos's pastel palettes, whose light text is hardly read (about 2:1):
// the same panels with dark text, and controls light enough for it, at 4.5:1
// or more (TestContrast). On a dark surface their text takes KC_TextTheme
static void KC_DeskSetupColors(GUI_Theme *theme)
{
    static const struct { EGUI_ThemeColor theme; Color text, dim, control, focus; } dark_text[] = {
        { EGUI_ThemeColor_Gray,   { 10, 20, 20, 255 }, { 36, 52, 52, 255 }, { 112, 140, 140, 255 }, { 148, 178, 176, 255 } },
        { EGUI_ThemeColor_Green,  { 14, 30,  4, 255 }, { 38, 58, 22, 255 }, { 142, 172,  98, 255 }, { 166, 196, 122, 255 } },
        { EGUI_ThemeColor_Red,    { 52,  6,  4, 255 }, { 84, 28, 24, 255 }, { 214, 140, 128, 255 }, { 232, 164, 152, 255 } },
        { EGUI_ThemeColor_Orange, { 46, 18,  2, 255 }, { 78, 42, 18, 255 }, { 222, 160, 104, 255 }, { 238, 184, 132, 255 } },
    };
    for (size_t i = 0; i < sizeof(dark_text) / sizeof(dark_text[0]); i++) {
        GUI_ThemeColors *colors = &theme->colors[dark_text[i].theme];
        colors->tx_color_0      = dark_text[i].text;
        colors->tx_color_1      = dark_text[i].dim;
        colors->bg_color_2      = dark_text[i].control;
        colors->bg_color_3      = dark_text[i].focus;
    }
    // The same windows with a dark title bar, darker in front, its text white
    GUI_ThemeColors *light  = &theme->colors[KC_LOOK_TITLE_LIGHT], *dark = &theme->colors[KC_LOOK_TITLE_DARK];
    *light                  = theme->colors[EGUI_ThemeColor_Gray];
    light->bg_color_2       = (Color){ 84, 108, 108, 255 };   // The controls' teal, darker
    light->bg_color_3       = (Color){ 66, 86, 86, 255 };
    *dark                   = theme->colors[EGUI_ThemeColor_Abstractica];
    light->tx_color_0       = dark->tx_color_0 = WHITE;
    GUI_ThemeColors *gold   = &theme->colors[KC_LOOK_TITLE_GOLD];
    *gold                   = *light;
    gold->bg_color_2        = (Color){ 138, 96, 22, 255 };
    gold->bg_color_3        = (Color){ 120, 80, 10, 255 };
}

// ShareTech for the chrome, Gray windows and bars, the editor and the
// terminal in Abstractica. Text areas keep Unifont
// (KC_Mono): monospaced, so columns line up.
void KC_DeskSetupLook(GUI_Setup *setup)
{
    KC_DeskSetupColors(&setup->theme);
    GUI_FontSetup *share = &setup->fonts[EGUI_Font_ShareTech];
    Font font = GUI_LoadFontLatin1(BROKY_FNT_ROOT "/ShareTech-Regular.ttf", 20);
    if (!IsFontValid(font)) return;     // Unifont stays the font
    GUI_UnloadFontAtlas(&share->atlas);
    share->atlas_reload_size    = 0;
    share->custom               = font;
    SetTextureFilter(share->custom.texture, share->texture_filter);
    setup->font                 = APP.settings.gui_unifont ? EGUI_Font_Default : EGUI_Font_ShareTech;
}

// The size of the text of the editor, the terminals, the explorer and the
// cockpits, the next one or the one before (step -1): 1x, 1.5x, 2x, 3x, 4x
// (Options, or Ctrl + and Ctrl -)
static void KC_DeskStepScale(int step)
{
    KC_MonoSetScale(&APP.mono, KC_MonoNextScale(APP.mono.scale, step));
    APP.settings.font_scale = APP.mono.scale;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, "Text size %gx", APP.mono.scale);
}

// The windows' chrome in ShareTech or in Unifont (ImKairos's default font)
void KC_DeskToggleGuiFont(void)
{
    APP.settings.gui_unifont = !APP.settings.gui_unifont;
    GUI_FontSetup *share = &GUI_CTX.setup->fonts[EGUI_Font_ShareTech];
    bool sharetech = IsFontValid(share->custom);
    GUI_CTX.setup->font = APP.settings.gui_unifont || !sharetech ? EGUI_Font_Default : EGUI_Font_ShareTech;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, "GUI font: %s", APP.settings.gui_unifont ? "Unifont" : "ShareTech");
}

// Steam Deck mode: a keyboard on the screen for whatever is being written
void KC_DeskToggleDeckMode(void)
{
    APP.settings.deck_mode = !APP.settings.deck_mode;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, APP.settings.deck_mode ? "Steam Deck mode: a click on a text field shows the keyboard (R1 turns it off)" : "Steam Deck mode off (R1 turns it on)");
}

// > GAMEPAD
// R1 turns Steam Deck mode on and off: the gamepad's button when the IDE sees
// one, and under Steam's Desktop layout, which sends R1 as Alt, an Alt pressed
// and released alone. What is between the gamepad and the IDE is read again
// every few seconds (_gamepad.h)
#define KC_PAD_PROBE_S  2.0

static struct {
    KC_Gamepad  probe;
    double      probed_at;
    bool        probed;
    bool        alt_down;
    bool        alt_alone;      // Nothing else pressed since Alt went down
} KC_PAD;

static bool KC_PadButtonR1(void)
{
    for (int i = 0; i < 4; i++)
        if (IsGamepadAvailable(i) && IsGamepadButtonPressed(i, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) return true;
    return false;
}

static bool KC_PadAnyGamepad(void)
{
    for (int i = 0; i < 4; i++)
        if (IsGamepadAvailable(i)) return true;
    return false;
}

// Alt (R1 in Steam's Desktop layout) pressed and released with nothing else
static bool KC_PadAltTap(void)
{
    bool down = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT), tapped = false;
    if (down && !KC_PAD.alt_down) KC_PAD.alt_alone = true;
    if (down) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) KC_PAD.alt_alone = false;
        for (int key = KEY_SPACE; key <= KEY_KB_MENU && KC_PAD.alt_alone; key++)
            if (key != KEY_LEFT_ALT && key != KEY_RIGHT_ALT && IsKeyDown(key)) KC_PAD.alt_alone = false;
    } else if (KC_PAD.alt_down) {
        tapped = KC_PAD.alt_alone;
    }
    KC_PAD.alt_down = down;
    return tapped;
}

static void KC_DeskGamepad(void)
{
    double now = GetTime();
    if (!KC_PAD.probed || now - KC_PAD.probed_at >= KC_PAD_PROBE_S) {
        KC_GamepadProbe(&KC_PAD.probe);
        KC_PAD.probed       = true;
        KC_PAD.probed_at    = now;
    }
    bool alt_tap = KC_PadAltTap() && KC_GamepadDesktopLayout(&KC_PAD.probe);
    if (KC_PadButtonR1() || alt_tap) KC_DeskToggleDeckMode();
}

// What the menu bar says of the input: the mode, short
static const char *KC_PadStatus(void)
{
    return APP.settings.deck_mode ? "Deck ON" : "Deck off";
}

// Its detail, small under it with the mouse on it: what is in the middle
static const char *KC_PadDetail(void)
{
    const char *pad = KC_GamepadDesktopLayout(&KC_PAD.probe) ? "Steam Input: Desktop layout"
                    : KC_PAD.probe.steam_input  ? "Steam Input: game layout"
                    : KC_PadAnyGamepad()        ? "Gamepad, no Steam Input"
                    : KC_PAD.probe.deck         ? "Deck controls, no gamepad"
                    : "No gamepad";
    return TextFormat("Steam Deck mode %s (click or R1)  |  %s", APP.settings.deck_mode ? "on: keyboard on text fields" : "off", pad);
}
// < GAMEPAD

// > FULLSCREEN
#define KC_FOCUS_KEY_S      0.5     // Alt or Super this recently: the user changed the window
#define KC_FOCUS_WAIT_S     0.3     // Between requests of the focus
#define KC_FOCUS_TRIES      3

static struct {
    bool        on;                 // Asked to the window manager
    Rectangle   shape;              // The window before it
    bool        maximized;
    double      switch_time;        // Last time Alt or Super was down
    double      ask_time;
    int         asked;              // Requests since the focus was lost
    bool        left;               // Lost by the user's hand: not taken back
    bool        was_focused;
    bool        started;            // The first time the window is not as the settings say yet
} KC_FULL;

// The window as it is out of fullscreen
void KC_DeskWindowShape(Rectangle *shape, bool *maximized)
{
    if (KC_FULL.on) {
        *shape      = KC_FULL.shape;
        *maximized  = KC_FULL.maximized;
        return;
    }
    Vector2 position    = GetWindowPosition();
    *shape      = (Rectangle){ position.x, position.y, (float)GetScreenWidth(), (float)GetScreenHeight() };
    *maximized  = IsWindowMaximized();
}

void KC_DeskToggleFullscreen(void)
{
    APP.settings.fullscreen = !APP.settings.fullscreen;
    KC_SettingsSave(&APP.settings);
    if (APP.settings.fullscreen) KC_AppStatus(false, "Fullscreen: F11 leaves it");
}

void KC_DeskToggleWallpaper(void)
{
    APP.settings.land = !APP.settings.land;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, APP.settings.land ? "Wallpaper: the land" : "Wallpaper: Voronoi plates");
}

void KC_DeskToggleWakeAfterLimit(void)
{
    APP.settings.wake_after_limit = !APP.settings.wake_after_limit;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, APP.settings.wake_after_limit ? "The ships stopped at the plan's limit go on when it resets"
                                                      : "The ships stopped at the plan's limit wait for you");
}

void KC_DeskToggleKeepFocus(void)
{
    APP.settings.keep_focus = !APP.settings.keep_focus;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, APP.settings.keep_focus ? "Fullscreen keeps the focus when a window opens; Alt+Tab goes to it" : "Fullscreen lets new windows take the focus");
}

// raylib's GLFW, not in raylib.h; weak: a raylib that hides them still links
extern void *glfwGetX11Display(void) __attribute__((weak));
extern unsigned long glfwGetX11Window(void *window) __attribute__((weak));

// A message to the window manager about this window (EWMH), `atom` the name of
// its second value or NULL; false without X11. libX11 is the one GLFW has loaded
static bool KC_DeskAskManager(const char *message, long action, const char *atom, long source)
{
    typedef struct { int type; unsigned long serial; int send_event; void *display; unsigned long window, message; int format; long data[5]; } Message;
    union { Message message; long pad[24]; } event = { 0 };     // An XEvent
    unsigned long (*root_window)(void *);
    unsigned long (*intern_atom)(void *, const char *, int);
    int (*send_event)(void *, unsigned long, int, long, void *);
    int (*flush)(void *);
    void *display = glfwGetX11Display != NULL && glfwGetX11Window != NULL ? glfwGetX11Display() : NULL;
    void *library = display != NULL ? dlopen("libX11.so.6", RTLD_LAZY) : NULL;
    if (library == NULL) return false;
    // C99 has no cast from dlsym's pointer to a function
    *(void **)&root_window  = dlsym(library, "XDefaultRootWindow");
    *(void **)&intern_atom  = dlsym(library, "XInternAtom");
    *(void **)&send_event   = dlsym(library, "XSendEvent");
    *(void **)&flush        = dlsym(library, "XFlush");
    bool found = root_window != NULL && intern_atom != NULL && send_event != NULL && flush != NULL;
    if (found) {
        event.message.type      = 33;       // ClientMessage
        event.message.window    = glfwGetX11Window(GetWindowHandle());
        event.message.message   = intern_atom(display, message, 0);
        event.message.format    = 32;
        event.message.data[0]   = action;
        event.message.data[1]   = atom != NULL ? (long)intern_atom(display, atom, 0) : 0;
        event.message.data[3]   = source;
        send_event(display, root_window(display), 0, (1L << 19) | (1L << 20), &event);    // Substructure notify and redirect
        flush(display);
    }
    dlclose(library);
    return found;
}

// Between frames: the window as the settings say. The window manager's own
// fullscreen, over panels and title bars, asked to it and not to GLFW: the
// manager follows the monitor when it changes (a Steam Deck in or out of its
// dock, another resolution) and raylib sees a window that changes size. With
// GLFW's, raylib keeps drawing at the old size and GLFW leaves fullscreen when
// the monitor goes, or sets the old resolution again
void KC_DeskFullscreen(void)
{
    bool started    = KC_FULL.started;
    KC_FULL.started = true;
    if (APP.settings.fullscreen == KC_FULL.on) return;
    if (APP.settings.fullscreen) {
        KC_DeskWindowShape(&KC_FULL.shape, &KC_FULL.maximized);
        if (!started && APP.settings.maximized) {
            KC_FULL.maximized = true;
            MaximizeWindow();
        }
    }
    KC_FULL.on = APP.settings.fullscreen;
    if (!KC_DeskAskManager("_NET_WM_STATE", KC_FULL.on ? 1 : 0, "_NET_WM_STATE_FULLSCREEN", 1)) ToggleFullscreen();
    // The manager gives back the size too, but not all of them do
    if (!KC_FULL.on && !KC_FULL.maximized) SetWindowSize((int)KC_FULL.shape.width, (int)KC_FULL.shape.height);
}

// The GUI's buffer covers the window, also on a monitor connected later
static void KC_DeskGrowBuffer(GUI_State *state)
{
    int width = state->buffer.texture.width, height = state->buffer.texture.height;
    if (GetScreenWidth() <= width && GetScreenHeight() <= height) return;
    UnloadRenderTexture(state->buffer);
    state->buffer = LoadRenderTexture((int)fmaxf((float)width, (float)GetScreenWidth()), (int)fmaxf((float)height, (float)GetScreenHeight()));
    SetTextureFilter(state->buffer.texture, TEXTURE_FILTER_POINT);
}

// SetWindowFocused asks as a program, and KWin refuses it to one without the
// focus. This asks as a taskbar does (source 2), which is obeyed
static void KC_DeskTakeFocus(void)
{
    if (!KC_DeskAskManager("_NET_ACTIVE_WINDOW", 2, NULL, 0)) SetWindowFocused();
}

// In fullscreen, a window that opens by itself does not keep the focus. After
// Alt or Super (Alt+Tab) it was the user: nothing is taken back
static void KC_DeskKeepFocus(void)
{
    double now = GetTime();
    if (IsWindowFocused()) {
        if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT) || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER)) KC_FULL.switch_time = now;
        if (KC_FULL.asked > 0) KC_AppStatus(false, "Another window opened: Alt+Tab goes to it");
        KC_FULL.asked       = 0;
        KC_FULL.was_focused = true;
        return;
    }
    if (KC_FULL.was_focused) {
        KC_FULL.was_focused = false;
        KC_FULL.ask_time    = 0;
        KC_FULL.left        = KC_FULL.switch_time > 0 && now - KC_FULL.switch_time < KC_FOCUS_KEY_S;
    }
    if (!APP.settings.keep_focus || !KC_FULL.on || IsWindowMinimized() || KC_FULL.left) return;
    if (KC_FULL.asked >= KC_FOCUS_TRIES || now - KC_FULL.ask_time < KC_FOCUS_WAIT_S) return;
    KC_FULL.asked++;
    KC_FULL.ask_time = now;
    KC_DeskTakeFocus();
}
// < FULLSCREEN

// Under the menu bar; over the tray, when there is a window in it
#define KC_TRAY_H       30
static int KC_TrayIds[GUI_MAX_OPEN_WINS], KC_TrayTotal;

Rectangle KC_DeskLimits(void)
{
    float tray = KC_TrayTotal > 0 ? KC_TRAY_H : 0;
    return (Rectangle){ 0, KC_MENU_H, (float)GetScreenWidth(), (float)GetScreenHeight() - KC_MENU_H - tray };
}

// > MENU
// The menu bar at the top, ImKairos controls on the screen: File (red),
// Options, Project, each with its icon of art/broky. Each opens its list as a
// dropdown (an overlay), closed by a click; File's Recent... opens the small
// Recent projects window under it.
#define KC_MENU_W       300
#define KC_MENU_COUNT   3
#define KC_RECENT_W     560     // The Recent projects window: names and paths
#define KC_MENU_BUTTON_W 112    // A button of the bar: its icon and its name
#define KC_MENU_STEP_W  40      // The - and + of the text size
#define KC_CLOCK_TIME_W 56
#define KC_CLOCK_HALF_W 48      // Its AM/PM button
#define KC_PAD_W        96      // The input's state, before the clock
#define KC_PAD_TIP_S    3       // Its detail stays this long after a click
#define KC_LOOK_MENU    EGUI_ThemeColor_KairosEditor    // Charcoal, as the editor: apart from the windows' gray

static int KC_MenuFileOwner, KC_MenuOptionsOwner, KC_MenuProjectOwner;
static Rectangle KC_MenuFileButton;    // Where File was drawn last: the Recent window opens under it
static Rectangle KC_RecentRows[KC_MAX_RECENTS], KC_RecentAnother;  // Its buttons, drawn last (the tests)
static int *KC_MenuRequest;     // A menu to open in the next frame (KC_SCRIPT)

// The dropdown of `count` rows under its button, its shadow; then its rows
static Rectangle KC_MenuBegin(int count, float width)
{
    GUI_BeginOverlay(true, false);
    Rectangle owner = GUI_OverlayCurrent()->owner_shape;
    Rectangle shape = { owner.x, owner.y + owner.height, width, (float)(count * KC_ROW_H) };
    GUI_DrawShadow(shape);
    return shape;
}

static bool KC_MenuItem(Rectangle menu, int row, const char *label)
{
    Rectangle rect = { menu.x, menu.y + row * KC_ROW_H, menu.width, KC_ROW_H };
    return GUI_Button(GUI_MakeBoxColor(rect, GUI_OverlayColors()), label, NULL);
}

// "Text size: 1x" with its - and +; true with the mouse on it: the menu stays
// open there, to press them until the text is right
static bool KC_MenuTextSize(Rectangle menu, int row)
{
    Rectangle rect      = { menu.x, menu.y + row * KC_ROW_H, menu.width, KC_ROW_H };
    Rectangle label     = { rect.x, rect.y, rect.width - 2 * KC_MENU_STEP_W, rect.height };
    Rectangle less      = { label.x + label.width, rect.y, KC_MENU_STEP_W, rect.height };
    Rectangle more      = { less.x + less.width, rect.y, KC_MENU_STEP_W, rect.height };
    DrawRectangleRec(label, GUI_GetThemeColors(GUI_OverlayColors()).bg_color_1);     // GUI_Text has no background
    GUI_Text(GUI_MakeBoxColor(label, GUI_OverlayColors()), TextFormat("Text size: %gx  (Ctrl +/-)", APP.mono.scale));
    if (GUI_Button(GUI_MakeBoxColor(less, GUI_OverlayColors()), "-", NULL)) KC_DeskStepScale(-1);
    if (GUI_Button(GUI_MakeBoxColor(more, GUI_OverlayColors()), "+", NULL)) KC_DeskStepScale(1);
    return CheckCollisionPointRec(GetMousePosition(), rect);
}

// New ship, talk to the commander, the recent projects (and another: the
// folder browser); build and restart, exit
static void KC_MenuFile(void)
{
    Rectangle menu = KC_MenuBegin(5, KC_MENU_W);
    if (KC_MenuItem(menu, 0, "New ship...  (Ctrl+O)"))  KC_SpaceOpenNewShip(NULL);
    if (KC_MenuItem(menu, 1, "Talk to commander"))      KC_SpaceTalkCommander(NULL);
    if (KC_MenuItem(menu, 2, "Recent..."))              KC_DeskOpenRecent();
    if (KC_MenuItem(menu, 3, APP.version[0] ? TextFormat("Build and restart: back to %s", APP.version_home) : "Build and restart"))
                                                        KC_AppRestart();
    if (KC_MenuItem(menu, 4, "Exit"))                   APP.quit = true;
    GUI_EndOverlay(menu, true);
}

// > RECENT
// A small window under File (its Recent...): the recent projects, a click opens
// one; Open another... goes to the folder browser (Change project)
static void KC_RecentContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    GUI_GridForXY(0, KC_ROW_H, 0);
    if (APP.history.count == 0) GUI_Text(GUI_MakeBox(GUI_GridNextY()), "No recent projects yet");
    for (int i = 0; i < APP.history.count; i++) {
        const char *path = APP.history.items[i].path;
        bool current = strcmp(path, APP.project) == 0;
        GUI_GridForCols(10, KC_ROW_H);
        KC_RecentRows[i] = GUI_GridNextXn(3);
        bool chosen = GUI_Button(GUI_MakeBoxColor(KC_RecentRows[i], current ? EGUI_ThemeColor_Green : GUI_GetThemeColor()), KC_Basename(path), NULL);
        GUI_Text(GUI_MakeBox(GUI_GridNextXn(7)), path);
        if (chosen) {
            GUI_MinimizeWindow(KC_RECENT_ID);
            KC_DeskShowProject(path);
            return;
        }
    }
    // At the bottom, on the right
    Rectangle area   = window->workspace;
    KC_RecentAnother = (Rectangle){ area.x + area.width / 2, area.y + area.height - KC_ROW_H, area.width / 2, KC_ROW_H };
    if (GUI_Button(GUI_MakeBoxColor(KC_RecentAnother, EGUI_ThemeColor_Orange), "Open another...", NULL)) {
        GUI_MinimizeWindow(KC_RECENT_ID);
        KC_LauncherFor(true);
        KC_DeskOpenLauncher(true);
    }
}

// Opened under File, as tall as its list; open, it closes
void KC_DeskOpenRecent(void)
{
    GUI_Window *window = GUI_GetWindow(KC_RECENT_ID);
    if (window != NULL && !window->minimized) { GUI_MinimizeWindow(KC_RECENT_ID); return; }
    int rows = (APP.history.count > 0 ? APP.history.count : 1) + 1;
    float width  = fminf(KC_RECENT_W, (float)GetScreenWidth() - 20);
    float height = fmaxf((rows + 2) * KC_ROW_H, GUI_CTX.setup->window_min.y);    // The rows, the title, a gap
    Rectangle shape = { fminf(KC_MenuFileButton.x, (float)GetScreenWidth() - width), KC_MENU_H, width, height };
    if (window != NULL) {
        window->shape = shape;
    } else {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_RECENT_ID, KC_RecentContents);
        opt.title           = "Recent projects";
        opt.colors          = KC_LOOK_TITLE_LIGHT;
        opt.focused_face    = true;
        opt.shape           = shape;
        opt.no_menu         = opt.no_resize = true;
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_RECENT_ID);
    GUI_RaiseWindow(KC_RECENT_ID);
}
// < RECENT

static void KC_MenuOptions(void)
{
    Rectangle menu = KC_MenuBegin(10, KC_MENU_W);
    if (KC_MenuItem(menu, 0, APP.settings.fullscreen ? "Fullscreen: on  (F11)" : "Fullscreen: off  (F11)")) KC_DeskToggleFullscreen();
    if (KC_MenuItem(menu, 1, APP.settings.keep_focus ? "Fullscreen keeps focus: on" : "Fullscreen keeps focus: off")) KC_DeskToggleKeepFocus();
    if (KC_MenuItem(menu, 2, APP.settings.music_on ? "Music: on  (M)" : "Music: off  (M)"))            KC_MusicToggle();
    if (KC_MenuItem(menu, 3, APP.settings.gui_unifont ? "GUI font: Unifont" : "GUI font: ShareTech")) KC_DeskToggleGuiFont();
    if (KC_MenuItem(menu, 4, APP.settings.pixel_font ? "Text font: pixel  (F)" : "Text font: Unifont  (F)")) KC_SpaceToggleFont();
    bool sizing = KC_MenuTextSize(menu, 5);
    if (KC_MenuItem(menu, 6, "Reset layout  (3 columns)"))                                      KC_DeskResetLayout();
    if (KC_MenuItem(menu, 7, APP.settings.deck_mode ? "Steam Deck mode: on" : "Steam Deck mode: off")) KC_DeskToggleDeckMode();
    if (KC_MenuItem(menu, 8, APP.settings.wake_after_limit ? "Wake ships when the limit resets: on" : "Wake ships when the limit resets: off"))
        KC_DeskToggleWakeAfterLimit();
    if (KC_MenuItem(menu, 9, APP.settings.land ? "Wallpaper: land" : "Wallpaper: Voronoi"))     KC_DeskToggleWallpaper();
    GUI_EndOverlay(menu, !sizing);
}

// Its main checkout run; what its ships are told, and whether it is as the
// other projects
static void KC_MenuProject(void)
{
    static const char *labels[EKC_Rules_Count] = { "AGENTS.md...", "Check structure...", "Check tests...", "Base instructions...", "Commander's instructions..." };
    Rectangle menu = KC_MenuBegin(EKC_Rules_Count + 1, KC_MENU_W);
    char branch[96], home[KC_PATH_MAX];
    bool open = KC_AppMainBranch(branch, sizeof(branch));
    if (open) KC_SyncMainCheckout(APP.project, home, sizeof(home));
    if (KC_MenuItem(menu, 0, TextFormat("Run %s%s", open ? branch : "dev", open && KC_AppIsItself(home) ? ": build and restart" : ""))) KC_AppRunIntegrated();
    for (int i = 0; i < EKC_Rules_Count; i++)
        if (KC_MenuItem(menu, i + 1, labels[i])) KC_RulesOpen((EKC_Rules)i);
    GUI_EndOverlay(menu, true);
}

// A project of the history in the Project window and the editor, no ship
// selected (a cockpit brought to the front selects its ship again)
void KC_DeskShowProject(const char *path)
{
    APP.session = -1;
    if (!KC_AppOpenProject(path)) return;
    if (APP.project_tab == EKC_ProjectTab_Home) APP.project_tab = EKC_ProjectTab_Files;
    KC_AppShowWindow(EKC_Win_Explorer);
}

// Text in the menu bar, centered on its height as a button's: GUI_Text puts it
// at the top
static void KC_MenuText(Rectangle shape, EGUI_ThemeColor colors, const char *text)
{
    GUI_Box box  = GUI_MakeBoxColor(shape, colors);
    box.shape.y  = GUI_TextCenterY(shape, box.opt.font) - GUI_GetFontSetup(box.opt.font)->border * GUI_CTX.state->scale;
    GUI_Text(box, text);
}

// The time at the right end of the bar. Its AM/PM is a button: 24 hours, where
// it says 24H, and back
static void KC_MenuClock(Rectangle bar)
{
    time_t now = time(NULL);
    const struct tm *local = localtime(&now);
    if (local == NULL) return;
    Rectangle half  = { bar.width - KC_CLOCK_HALF_W, 0, KC_CLOCK_HALF_W, KC_MENU_H };
    Rectangle hours = { half.x - KC_CLOCK_TIME_W, 0, KC_CLOCK_TIME_W, KC_MENU_H };
    int hour = APP.settings.clock_24h ? local->tm_hour : (local->tm_hour + 11) % 12 + 1;
    KC_MenuText(hours, KC_LOOK_MENU, TextFormat(APP.settings.clock_24h ? "%02d:%02d" : "%2d:%02d", hour, local->tm_min));
    if (GUI_Button(GUI_MakeBoxColor(half, KC_LOOK_MENU), APP.settings.clock_24h ? "24H" : local->tm_hour < 12 ? "AM" : "PM", NULL)) {
        APP.settings.clock_24h = !APP.settings.clock_24h;
        KC_SettingsSave(&APP.settings);
    }
}

static double KC_PadClicked = -100;

// The detail of the input's state, in small text under its button, right-aligned
// to it so that it stays on the screen
static void KC_PadTip(Rectangle input)
{
    bool over = CheckCollisionPointRec(GetMousePosition(), input);
    if (!over && GetTime() - KC_PadClicked > KC_PAD_TIP_S) return;
    Font font       = GUI_GetFontAsset(GUI_GetFont());
    float size      = floorf(font.baseSize * 0.75f);
    const char *text = KC_PadDetail();
    Vector2 measure = MeasureTextEx(font, text, size, 0);
    Rectangle tip   = { input.x + input.width - measure.x - 12, input.y + input.height + 2, measure.x + 12, measure.y + 6 };
    if (tip.x < 0) tip.x = 0;
    GUI_ThemeColors colors = GUI_GetThemeColors(KC_LOOK_MENU);
    DrawRectangleRec(tip, colors.bg_color_1);
    DrawRectangleLinesEx(tip, 1, colors.bg_color_3);
    DrawTextEx(font, text, (Vector2){ floorf(tip.x + 6), floorf(tip.y + 3) }, size, 0, colors.tx_color_0);
}

static void KC_DeskMenuBar(void)
{
    Rectangle bar = { 0, 0, (float)GetScreenWidth(), KC_MENU_H };
    DrawRectangleRec(bar, GUI_GetThemeColors(KC_LOOK_MENU).bg_color_1);     // GUI_Text has no background
    GUI_GridReset(bar);
    GUI_GridForXY(KC_MENU_BUTTON_W, KC_MENU_H, 0);
    if (KC_MenuRequest != NULL) GUI_OverlayOpenFor(EGUI_Overlay_ButtonMenu, KC_MenuRequest);
    KC_MenuRequest = NULL;
    GUI_Icons *icons = GUI_GetIcons();
    KC_MenuFileButton = GUI_GridNextX();
    GUI_ButtonMenu(GUI_MakeBoxColor(KC_MenuFileButton, EGUI_ThemeColor_KairosRed), &KC_MenuFileOwner, "File", &icons->New, KC_MenuFile);
    GUI_ButtonMenu(GUI_MakeBoxColor(GUI_GridNextX(), KC_LOOK_MENU), &KC_MenuOptionsOwner, "Options", &icons->Setup, KC_MenuOptions);
    GUI_ButtonMenu(GUI_MakeBoxColor(GUI_GridNextX(), KC_LOOK_MENU), &KC_MenuProjectOwner, "Project", &icons->Open, KC_MenuProject);
    KC_MenuClock(bar);
    Rectangle input = { bar.width - KC_CLOCK_HALF_W - KC_CLOCK_TIME_W - KC_PAD_W, 0, KC_PAD_W, KC_MENU_H };
    if (GUI_Button(GUI_MakeBoxColor(input, APP.settings.deck_mode ? KC_TextTheme(KC_LOOK_MENU, EGUI_ThemeColor_Green) : KC_LOOK_MENU), KC_PadStatus(), NULL)) {
        KC_DeskToggleDeckMode();
        KC_PadClicked = GetTime();
    }
    KC_PadTip(input);
    // The last message, up to the clock
    float message_w = bar.width - KC_MENU_COUNT * KC_MENU_BUTTON_W - 24 - KC_CLOCK_TIME_W - KC_CLOCK_HALF_W - KC_PAD_W;
    if (APP.status[0] != '\0' && GetTime() - APP.status_time < 8) {
        Rectangle status = { KC_MENU_COUNT * KC_MENU_BUTTON_W + 16, 0, message_w, KC_MENU_H };
        KC_MenuText(status, APP.status_error ? KC_TextTheme(KC_LOOK_MENU, EGUI_ThemeColor_Red) : KC_LOOK_MENU, APP.status);
    } else if (APP.version[0] != '\0') {
        // Never forgotten which version it is
        Rectangle version = { KC_MENU_COUNT * KC_MENU_BUTTON_W + 16, 0, message_w, KC_MENU_H };
        KC_MenuText(version, KC_TextTheme(KC_LOOK_MENU, EGUI_ThemeColor_Orange),
            TextFormat("Trying %s, not merged to %s", APP.version, APP.version_home));
    }
}
// < MENU

// > RESTART
// A ship's version of the IDE tried without merging it to dev: what it will do
// and its button; then, for any restart, what stopped the sync and the button
// that sends it to a new ship
static Rectangle KC_RESTART_GO, KC_RESTART_SEND;    // Where its buttons were drawn

static void KC_RestartLine(EGUI_ThemeColor color, const char *text)
{
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), color), text);
}

static void KC_RestartContents(GUI_Window *window)
{
    (void)window;
    EGUI_ThemeColor plain = KC_LOOK_WINDOWS, red = KC_TextTheme(KC_LOOK_WINDOWS, EGUI_ThemeColor_Red);
    bool stopped    = APP.restart_step == EKC_Restart_Conflicts || APP.restart_step == EKC_Restart_Blocked;
    bool cuts       = APP.restart_step == EKC_Restart_Cuts;
    bool of_ship    = APP.restart_ship >= 0 && APP.restart_ship < APP.session_count;
    KC_RESTART_GO   = KC_RESTART_SEND = (Rectangle){ 0 };
    if (stopped) {
        bool conflicts = APP.restart_step == EKC_Restart_Conflicts;
        KC_RestartLine(red, TextFormat(conflicts ? "%s and %s have conflicts in:" : "git does not merge %s into %s:", APP.restart_ref, APP.restart_branch));
        const char *line = APP.restart_detail;
        for (int i = 0; i < 8 && *line != '\0'; i++) {
            int length = (int)strcspn(line, "\n");
            KC_RestartLine(plain, TextFormat("    %.*s", length < 200 ? length : 200, line));
            line += (int)strcspn(line, "\n");
            if (*line == '\n') line++;
        }
        if (*line != '\0') KC_RestartLine(plain, "    ...");
        KC_RestartLine(plain, "Nothing was merged and the IDE did not restart. A new ship can solve it in its own worktree.");
    } else if (cuts) {
        KC_RestartLine(red, "That version cannot take the running ships. These are in the middle of a turn:");
        const char *line = APP.restart_detail;
        for (int i = 0; i < 8 && *line != '\0'; i++) {
            KC_RestartLine(plain, TextFormat("    %.*s", (int)strcspn(line, "\n"), line));
            line += strcspn(line, "\n");
            if (*line == '\n') line++;
        }
        if (*line != '\0') KC_RestartLine(plain, "    ...");
        KC_RestartLine(plain, "Restarting cuts them; once back they are told to go on. Or close this and wait until they end.");
    } else if (of_ship) {
        const KC_Session *session = &APP.sessions[APP.restart_ship];
        KC_RestartLine(plain, TextFormat("Tries the version of %s (%s) without merging it to %s.", session->name, session->branch, APP.restart_base));
        KC_RestartLine(plain, TextFormat("1. Sync: fetches, and merges %s into the ship's branch. %s does not change, nothing is pushed.", APP.restart_base, APP.restart_base));
        KC_RestartLine(plain, "2. Builds its worktree, with its uncommitted changes.");
        KC_RestartLine(plain, "3. Restarts the IDE with it. The ships and the terminals go on meanwhile.");
        KC_RestartLine(plain, "To go back: File > Build and restart.");
        if (APP.restart_step == EKC_Restart_Failed) KC_RestartLine(red, TextFormat("%.300s", APP.restart_detail));
    }
    if (APP.rebuild.running) KC_RestartLine(plain, APP.restart_step == EKC_Restart_Sync ? "Syncing..." : "Building...");
    GUI_GridForCols(4, KC_ROW_H);
    if (stopped) {
        KC_RESTART_SEND = GUI_GridNextXn(2);
        if (GUI_Button(GUI_MakeBoxColor(KC_RESTART_SEND, EGUI_ThemeColor_Green), "Send to a new ship", NULL) && KC_AppRestartSend()) {
            GUI_MinimizeWindow(KC_RESTART_ID);
            KC_SpaceOpenCockpit(APP.session_count - 1);
        }
    } else if (cuts) {
        KC_RESTART_GO = GUI_GridNextXn(2);
        if (GUI_Button(GUI_MakeBoxColor(KC_RESTART_GO, EGUI_ThemeColor_Red), "Cut them and restart", NULL)) KC_AppRestartAnyway();
    } else if (of_ship && !APP.rebuild.running) {
        KC_RESTART_GO = GUI_GridNextXn(2);
        if (GUI_Button(GUI_MakeBoxColor(KC_RESTART_GO, EGUI_ThemeColor_Green), "Sync, build and restart", NULL)) KC_AppRestartShip(APP.restart_ship);
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) GUI_MinimizeWindow(KC_RESTART_ID);
}

void KC_DeskOpenRestart(void)
{
    if (GUI_GetWindow(KC_RESTART_ID) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_RESTART_ID, KC_RestartContents);
        opt.title           = "Restart";
        opt.colors          = KC_LOOK_WINDOWS;
        opt.focused_face    = true;
        float width = fminf(820, GetScreenWidth() - 40.0f), height = fminf(400, GetScreenHeight() - 80.0f);
        opt.shape           = (Rectangle){ (GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2, width, height };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_RESTART_ID);
    GUI_RaiseWindow(KC_RESTART_ID);
}

static void KC_DeskAwakeShip(int index, char *out, size_t size)
{
    const KC_Session *session = &APP.sessions[index];
    if (session->term < 0 || !APP.terms[session->term].running) return;
    size_t at = strlen(out);
    snprintf(out + at, size - at, "%s:%d,", session->id, KC_SpaceCockpitShown(index));
}

void KC_DeskAwakeShips(char *out, size_t size)
{
    out[0] = '\0';
    for (int i = 0; i < APP.session_count; i++)
        if (i != APP.session) KC_DeskAwakeShip(i, out, size);
    if (KC_AppSession() != NULL) KC_DeskAwakeShip(APP.session, out, size);
}

void KC_DeskWakeShips(const char *ships)
{
    char id[sizeof(APP.sessions[0].id)];
    int shown, length;
    for (; sscanf(ships, "%39[^:]:%d,%n", id, &shown, &length) == 2; ships += length) {
        for (int i = 0; i < APP.session_count; i++) {
            if (strcmp(APP.sessions[i].id, id) != 0) continue;
            if (shown) KC_SpaceOpenCockpit(i);
            else if (APP.sessions[i].state == EKC_Ship_Dormant) KC_AppStartClaude(&APP.sessions[i]);
        }
    }
}
// < RESTART

static bool KC_DeskVisible(EKC_Win win)
{
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    return window != NULL && !window->minimized;
}

void KC_DeskOpenWindow(EKC_Win win)
{
    if (GUI_GetWindow(KC_WIN_ID(win)) != NULL) return;
    KC_Placement *placement = &APP.workspace.windows[win];
    GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_WIN_ID(win), KC_WIN_CONTENTS[win]);
    opt.title           = KC_WIN_TITLES[win];
    opt.focused_face    = false;
    opt.colors          = win == EKC_Win_Explorer ? KC_LOOK_WINDOWS : KC_LOOK_TITLE_DARK;
    opt.shape           = (Rectangle){ placement->x, placement->y, placement->width, placement->height };
    // The project is part of the desk: no title bar, it is not closed nor moved
    if (win == EKC_Win_Explorer) opt.no_title = opt.no_close = opt.no_menu = opt.no_move = opt.no_resize = true;
    GUI_OpenWindowOpt(opt);
    // The project in its slot of the desk; the others float
    if (win == EKC_Win_Explorer) GUI_DockWindow(opt.id, KC_SLOT_FOLDER);
}

void KC_DeskOpenLauncher(bool show)
{
    GUI_Window *window = GUI_GetWindow(KC_LAUNCHER_ID);
    if (window == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_LAUNCHER_ID, KC_LauncherContents);
        opt.title           = "Choose a project";
        opt.colors          = KC_LOOK_TITLE_LIGHT;
        opt.focused_face    = true;
        float width = fminf(860, (float)GetScreenWidth() - 40), height = fminf(620, (float)GetScreenHeight() - 120);
        opt.shape           = (Rectangle){ ((float)GetScreenWidth() - width) / 2, 70, width, height };
        window = GUI_OpenWindowOpt(opt);
    }
    if (show) {
        GUI_RestoreWindow(KC_LAUNCHER_ID);
        GUI_RaiseWindow(KC_LAUNCHER_ID);
    } else {
        GUI_MinimizeWindow(KC_LAUNCHER_ID);
    }
}

// > DOCKING
// The desk's layout: three columns, two cockpits and at the right the orbit
// over the project (the explorer of the focused ship's worktree). Its
// sizes come from the settings and follow the edges as they are dragged.
// The editor, the terminal and the other windows float over it; any window
// dropped on a slot's target docks there.
static const GUI_DockLayout KC_DESK_LAYOUT = {
    .name       = "Commander",
    .columns    = 3,   .rows = 2,   .slot_count = 4,
    .slots = {
        [KC_SLOT_AGENT_A]   = { .id = "agent_a", .x = 0, .y = 0, .x_end = 0, .y_end = 1 },
        [KC_SLOT_AGENT_B]   = { .id = "agent_b", .x = 1, .y = 0, .x_end = 1, .y_end = 1 },
        [KC_SLOT_ORBIT]     = { .id = "orbit",   .x = 2, .y = 0, .x_end = 2, .y_end = 0 },
        [KC_SLOT_FOLDER]    = { .id = "folder",  .x = 2, .y = 1, .x_end = 2, .y_end = 1 },
    },
};

void KC_DeskSetupLayout(void)
{
    float side  = Clamp(APP.settings.side_width, 0.1f, 0.6f);
    float orbit = Clamp(APP.settings.orbit_height, 0.1f, 0.9f);
    float split = Clamp(APP.settings.agents_split, 0.1f, 0.9f) * (1 - side);
    GUI_SetDockLayoutCustom(&KC_DESK_LAYOUT);
    Rectangle *rects = GUI_CTX.state->dock_rects;
    rects[KC_SLOT_AGENT_A]  = (Rectangle){ 0, 0, split, 1 };
    rects[KC_SLOT_AGENT_B]  = (Rectangle){ split, 0, 1 - side - split, 1 };
    rects[KC_SLOT_ORBIT]    = (Rectangle){ 1 - side, 0, side, orbit };
    rects[KC_SLOT_FOLDER]   = (Rectangle){ 1 - side, orbit, side, 1 - orbit };
}

// The project's editor and terminal where they floated (each project keeps
// its shapes); the layout's windows stay docked as they are
void KC_DeskApplyLayout(void)
{
    for (int i = EKC_Win_Editor; i < EKC_Win_Count; i++) {
        GUI_Window *window      = GUI_GetWindow(KC_WIN_ID(i));
        KC_Placement *placement = &APP.workspace.windows[i];
        if (window == NULL || window->docked || window->maximized) continue;
        window->shape = (Rectangle){ placement->x, placement->y, placement->width, placement->height };
    }
}

// The desk as it starts: the orbit and the project docked at the right, the
// cockpits in sight in the two columns, the editor and the terminal floating
void KC_DeskDockAll(void)
{
    if (GUI_GetDockLayout(GUI_CTX.state->dock_layout) != &GUI_CTX.state->dock_custom) KC_DeskSetupLayout();
    KC_SpaceOpenOrbit();
    if (GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer)) == NULL) KC_DeskOpenWindow(EKC_Win_Explorer);
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        if (window == NULL) continue;
        if (window->maximized) GUI_UnmaximizeWindow(window->id);
        if (i != EKC_Win_Explorer) GUI_UndockWindow(window->id);
    }
    GUI_RestoreWindow(KC_WIN_ID(EKC_Win_Explorer));
    int orbit = GUI_GetDockedWindow(KC_SLOT_ORBIT), folder = GUI_GetDockedWindow(KC_SLOT_FOLDER);
    if (orbit != 0 && orbit != KC_ORBIT_ID) GUI_UndockWindow(orbit);
    if (folder != 0 && folder != KC_WIN_ID(EKC_Win_Explorer)) GUI_UndockWindow(folder);
    GUI_DockWindow(KC_ORBIT_ID, KC_SLOT_ORBIT);
    GUI_DockWindow(KC_WIN_ID(EKC_Win_Explorer), KC_SLOT_FOLDER);
    // The cockpits in sight, front first, into the two columns
    for (int slot = KC_SLOT_AGENT_A; slot <= KC_SLOT_AGENT_B; slot++) {
        int id = GUI_GetDockedWindow(slot);
        if (id != 0 && (id < KC_SHIP_WIN_ID(0) || id >= KC_SHIP_WIN_ID(KC_MAX_SESSIONS))) GUI_UndockWindow(id);
    }
    for (int z = 0; z < GUI_CountWindows(); z++) {
        GUI_Window *window = GUI_GetWindowByZindex(z);
        if (window == NULL || window->minimized || window->id < KC_SHIP_WIN_ID(0) || window->id >= KC_SHIP_WIN_ID(KC_MAX_SESSIONS)) continue;
        if (window->maximized) GUI_UnmaximizeWindow(window->id);
        if (window->docked && window->dock_slot <= KC_SLOT_AGENT_B) continue;
        int slot = GUI_GetDockedWindow(KC_SLOT_AGENT_A) == 0 ? KC_SLOT_AGENT_A : GUI_GetDockedWindow(KC_SLOT_AGENT_B) == 0 ? KC_SLOT_AGENT_B : -1;
        if (slot >= 0) GUI_DockWindow(window->id, slot);
    }
    KC_AppStatus(false, "Desk: cockpits, orbit and project docked");
}

void KC_DeskResetLayout(void)
{
    APP.settings.side_width     = KC_SIDE_WIDTH;
    APP.settings.orbit_height   = KC_ORBIT_HEIGHT;
    APP.settings.agents_split   = KC_AGENTS_SPLIT;
    KC_DeskSetupLayout();
    KC_DeskDockAll();
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, "Layout: the three columns, as at first");
}

#define KC_DESK_MARGIN      0.025f      // Around a cockpit column alone, of the width (half of it above and below)

// A slot with a window docked and in sight
static bool KC_DeskSlotShown(int slot)
{
    GUI_Window *window = GUI_GetWindow(GUI_GetDockedWindow(slot));
    return window != NULL && !window->minimized;
}

// The two cockpit columns shown and sharing their edge, the user's split
static bool KC_DeskCockpitsSplit(void)
{
    const Rectangle *rects = GUI_CTX.state->dock_rects;
    return KC_DeskSlotShown(KC_SLOT_AGENT_A) && KC_DeskSlotShown(KC_SLOT_AGENT_B)
        && fabsf(rects[KC_SLOT_AGENT_A].x + rects[KC_SLOT_AGENT_A].width - rects[KC_SLOT_AGENT_B].x) < 0.0001f;
}

// Before the windows, each frame: a cockpit column alone (the other without
// a window) takes the width of both, with a margin around it where the land
// shows; the empty one lies in its right margin, so that the edge of the
// right column is still there to drag. With both, the split the user left
void KC_DeskFitCockpits(void)
{
    if (GUI_CTX.state->dock_layout != EGUI_DockLayout_Custom) return;
    Rectangle *rects    = GUI_CTX.state->dock_rects;
    float width         = rects[KC_SLOT_ORBIT].x;
    if (width <= 0) return;
    if (KC_DeskCockpitsSplit()) APP.settings.agents_split = rects[KC_SLOT_AGENT_A].width / width;
    float split         = Clamp(APP.settings.agents_split, 0.1f, 0.9f) * width;
    bool a = KC_DeskSlotShown(KC_SLOT_AGENT_A), b = KC_DeskSlotShown(KC_SLOT_AGENT_B);
    rects[KC_SLOT_AGENT_A] = (Rectangle){ 0, 0, split, 1 };
    rects[KC_SLOT_AGENT_B] = (Rectangle){ split, 0, width - split, 1 };
    if (a == b || APP.limits.width <= 0 || APP.limits.height <= 0) return;
    float pixels    = floorf(fmaxf(8, APP.limits.width * KC_DESK_MARGIN));
    float side      = pixels / APP.limits.width, top = pixels / 2 / APP.limits.height;
    rects[a ? KC_SLOT_AGENT_A : KC_SLOT_AGENT_B] = (Rectangle){ side, top, width - 2 * side, 1 - 2 * top };
    // Apart from the window's edge, which then is not one to drag
    rects[a ? KC_SLOT_AGENT_B : KC_SLOT_AGENT_A] = (Rectangle){ width - side / 2, 0, side / 2, 1 };
}

// The windows as the user left them: the columns' sizes into the settings,
// the floating shapes into the workspace
void KC_DeskCapture(void)
{
    const Rectangle *rects = GUI_CTX.state->dock_rects;
    if (GUI_CTX.state->dock_layout == EGUI_DockLayout_Custom) {
        float side = rects[KC_SLOT_ORBIT].width;
        APP.settings.side_width     = side;
        APP.settings.orbit_height   = rects[KC_SLOT_ORBIT].height;
        if (side < 1 && KC_DeskCockpitsSplit()) APP.settings.agents_split = rects[KC_SLOT_AGENT_A].width / (1 - side);
    }
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window      = GUI_GetWindow(KC_WIN_ID(i));
        KC_Placement *placement = &APP.workspace.windows[i];
        if (window == NULL) continue;
        Rectangle shape = window->docked ? window->float_shape : window->maximized ? window->restore_shape : window->shape;
        placement->docked   = window->docked;
        placement->slot     = window->docked ? window->dock_slot : placement->slot;
        placement->x        = shape.x;
        placement->y        = shape.y;
        placement->width    = shape.width;
        placement->height   = shape.height;
    }
}

// The dock only with a window on screen: alone over the space, its edges
// between empty slots would show and take the clicks
static bool KC_DeskAnyWindowShown(void)
{
    for (int i = 0; i < GUI_MAX_OPEN_WINS; i++) {
        GUI_Window *window = &GUI_CTX.state->window_s[i];
        if (window->id != 0 && !window->minimized) return true;
    }
    return false;
}
// < DOCKING

// > BARS
static long KC_DeskMemoryKiB(void)
{
    static double next_read;
    static long resident = -1;
    if (GetTime() < next_read) return resident;
    next_read = GetTime() + 2;
    char line[256];
    FILE *file = fopen("/proc/self/status", "r");
    if (file == NULL) return resident;
    while (fgets(line, sizeof(line), file) != NULL)
        if (sscanf(line, "VmRSS: %ld kB", &resident) == 1) break;
    fclose(file);
    return resident;
}


// > TRAY
// A window minimized while its menu (ImKairos's arrow) was open goes to the
// tray: its Minimize; the IDE's own minimizes (a dialog closed, a cockpit
// away, the Orbit's toggles) do not: they have their buttons elsewhere
#define KC_TRAY_BUTTON_W 200

static Rectangle KC_TrayShapes[GUI_MAX_OPEN_WINS];

int KC_DeskTrayCount(void) { return KC_TrayTotal; }

Rectangle KC_DeskTrayButton(int id)
{
    for (int i = 0; i < KC_TrayTotal; i++)
        if (KC_TrayIds[i] == id) return KC_TrayShapes[i];
    return (Rectangle){ 0 };
}

// The windows shown with their menu open, by their place in window_s: the
// ones that may go to the tray in this frame
static void KC_TrayMenus(bool menu[GUI_MAX_OPEN_WINS])
{
    for (int i = 0; i < GUI_MAX_OPEN_WINS; i++) {
        GUI_Window *window = &GUI_CTX.state->window_s[i];
        menu[i] = window->id != 0 && !window->minimized && GUI_OverlayOpenedBy(window);
    }
}

static void KC_TrayAdd(int id)
{
    for (int k = 0; k < KC_TrayTotal; k++)
        if (KC_TrayIds[k] == id) return;
    if (KC_TrayTotal < GUI_MAX_OPEN_WINS) KC_TrayIds[KC_TrayTotal++] = id;
}

// The windows of `menu` minimized since then join the tray, at its end; the
// ones shown again or closed leave it
static void KC_TrayUpdate(const bool menu[GUI_MAX_OPEN_WINS])
{
    int kept = 0;
    for (int i = 0; i < KC_TrayTotal; i++) {
        GUI_Window *window = GUI_GetWindow(KC_TrayIds[i]);
        if (window != NULL && window->minimized) KC_TrayIds[kept++] = KC_TrayIds[i];
    }
    KC_TrayTotal = kept;
    for (int i = 0; menu != NULL && i < GUI_MAX_OPEN_WINS; i++) {
        GUI_Window *window = &GUI_CTX.state->window_s[i];
        if (window->id != 0 && window->minimized && menu[i]) KC_TrayAdd(window->id);
    }
}

void KC_DeskMinimize(int id)
{
    if (GUI_GetWindow(id) == NULL) return;
    GUI_MinimizeWindow(id);
    KC_TrayAdd(id);
}

// Up again, in front; a cockpit as the Orbit opens it (its slot, its ship)
static void KC_TrayRestore(int id)
{
    int ship = id - KC_SHIP_WIN_ID(0);
    if (ship >= 0 && ship < APP.session_count) { KC_SpaceOpenCockpit(ship); return; }
    GUI_RestoreWindow(id);
    GUI_RaiseWindow(id);
}

// At the very bottom, over the windows: a button each, its title and icon,
// in its title bar's colors
static void KC_DeskTray(void)
{
    KC_TrayUpdate(NULL);
    if (KC_TrayTotal == 0) return;
    Rectangle bar = { 0, (float)GetScreenHeight() - KC_TRAY_H, (float)GetScreenWidth(), KC_TRAY_H };
    DrawRectangleRec(bar, GUI_GetThemeColors(KC_LOOK_MENU).bg_color_1);
    float width = fminf(KC_TRAY_BUTTON_W, (bar.width - 4) / KC_TrayTotal - 4);
    int restore = 0;
    for (int i = 0; i < KC_TrayTotal; i++) {
        GUI_Window *window  = GUI_GetWindow(KC_TrayIds[i]);
        KC_TrayShapes[i]    = (Rectangle){ floorf(4 + i * (width + 4)), bar.y + 2, floorf(width), KC_TRAY_H - 4 };
        const char *title   = window->title != NULL && window->title[0] != '\0' ? window->title : "Window";
        if (GUI_Button(GUI_MakeBoxColor(KC_TrayShapes[i], window->colors), title, window->icon)) restore = window->id;
    }
    if (restore != 0) KC_TrayRestore(restore);
}
// < TRAY

// < BARS

// > FRAME
#define KC_SPLASH_S     1.6

static void KC_DeskSplash(double elapsed)
{
    if (!IsTextureValid(APP.splash) || elapsed > KC_SPLASH_S) return;
    float opacity = elapsed > KC_SPLASH_S - 0.4 ? (float)((KC_SPLASH_S - elapsed) / 0.4) : 1.0f;
    float width = (float)GetScreenWidth(), height = (float)GetScreenHeight();
    float scale = fminf(width / APP.splash.width, height / APP.splash.height);
    Rectangle dest = { (width - APP.splash.width * scale) / 2, (height - APP.splash.height * scale) / 2,
                       APP.splash.width * scale, APP.splash.height * scale };
    DrawRectangle(0, 0, (int)width, (int)height, Fade(BLACK, opacity));
    DrawTexturePro(APP.splash, (Rectangle){ 0, 0, (float)APP.splash.width, (float)APP.splash.height },
        dest, (Vector2){ 0, 0 }, 0, Fade(WHITE, opacity));
}

// The land behind every window (_wallpaper.h), made for the screen divided by
// KC_LandPixel (KC_WALLPAPER_PIXEL, more on a screen wider than its painted
// horizon) and drawn that much bigger: its pixels are the art's,
// whole. Its texture changes only when its animation takes a step. When the
// screen changes size, the one there is stretched by a whole factor to cover
// it until the size holds a moment; then the same land (its seed) is made
// again for it
#define KC_WALLPAPER_SETTLE_S   0.3

// Options > Wallpaper off: the Voronoi plates, at half the screen's size and
// drawn twice as big (more on a bigger screen, at a whole factor), made again
// only for a bigger screen
static void KC_DeskPlates(void)
{
    int width = (GetScreenWidth() + 1) / 2, height = (GetScreenHeight() + 1) / 2;
    if (!IsTextureValid(APP.plates) || APP.plates.width < width || APP.plates.height < height) {
        if (IsTextureValid(APP.plates)) UnloadTexture(APP.plates);
        Image image = KC_WallpaperImage(width, height, APP.wallpaper_seed);
        APP.plates  = LoadTextureFromImage(image);
        UnloadImage(image);
    }
    float scale = ceilf(fmaxf(2, fmaxf((float)GetScreenWidth() / APP.plates.width, (float)GetScreenHeight() / APP.plates.height)));
    DrawTextureEx(APP.plates, (Vector2){ 0, 0 }, 0, scale, WHITE);
}

static void KC_DeskWallpaper(void)
{
    if (!APP.settings.land) { KC_DeskPlates(); return; }
    int pixel   = KC_LandPixel(&APP.land, GetScreenWidth());
    int width   = (GetScreenWidth() + pixel - 1) / pixel;
    int height  = (GetScreenHeight() + pixel - 1) / pixel;
    bool fits   = IsTextureValid(APP.wallpaper) && APP.wallpaper.width == width && APP.wallpaper.height == height;
    if (fits) APP.wallpaper_resized = 0;
    else if (APP.wallpaper_resized == 0) APP.wallpaper_resized = GetTime();
    if (!fits && (!IsTextureValid(APP.wallpaper) || GetTime() - APP.wallpaper_resized >= KC_WALLPAPER_SETTLE_S)) {
        KC_LandMake(&APP.land, width, height, APP.wallpaper_seed);
        if (IsTextureValid(APP.wallpaper)) UnloadTexture(APP.wallpaper);
        Image image = GenImageColor(width, height, BLACK);
        APP.wallpaper = LoadTextureFromImage(image);
        UnloadImage(image);
        SetTextureFilter(APP.wallpaper, TEXTURE_FILTER_POINT);
        APP.wallpaper_resized = 0;
    }
    if (!IsTextureValid(APP.wallpaper)) return;
    if (APP.land.width == APP.wallpaper.width && APP.land.height == APP.wallpaper.height && KC_LandFrame(&APP.land, GetTime()))
        UpdateTexture(APP.wallpaper, APP.land.pixels);
    float scale = ceilf(fmaxf((float)pixel, fmaxf((float)GetScreenWidth() / APP.wallpaper.width, (float)GetScreenHeight() / APP.wallpaper.height)));
    DrawTextureEx(APP.wallpaper, (Vector2){ 0, 0 }, 0, scale, WHITE);
}

// One frame of the IDE: shortcuts, the view into its pixel canvas, the
// windows into the GUI buffer, then both on screen with the splash and the
// cursor. Without `update` the last frames are shown again.
void KC_DeskFrame(GUI_State *state, bool update)
{
    if (update) {
        bool menu[GUI_MAX_OPEN_WINS];
        KC_TrayMenus(menu);
        KC_DeskFullscreen();
        KC_DeskGrowBuffer(state);
        KC_DeskKeepFocus();
        KC_KeyboardBegin();
        KC_SpaceVoicePoll();
        KC_DeskGamepad();
        KC_DeskShortcuts();
        APP.limits = KC_DeskLimits();
        KC_SpaceDraw();
        BeginTextureMode(state->buffer);
            ClearBackground(BLANK);
            GUI_BeginDraw(EGUI_Cursor_Default);
                EGUI_DockLayout layout = state->dock_layout;
                if (!KC_DeskAnyWindowShown()) state->dock_layout = EGUI_DockLayout_Free;
                KC_DeskFitCockpits();
                GUI_UpdateAndDrawWindows(APP.limits);
                state->dock_layout = layout;
                KC_SpaceTalkChoice();
                // After the windows: its dropdowns over them (ImKairos's layers)
                KC_DeskMenuBar();
                KC_DeskTray();
                KC_DeskCapture();
            GUI_EndDraw();
            KC_TrayUpdate(menu);
        EndTextureMode();
        KC_KeyboardDraw(APP.settings.deck_mode);
    }
    BeginDrawing();
        ClearBackground(BLACK);
        KC_DeskWallpaper();
        DrawTextureRec(state->buffer.texture, FlipYRec(GetSourceRec(state->buffer.texture)), (Vector2){ 0, 0 }, WHITE);
        KC_KeyboardPresent(APP.settings.keyboard_opacity);
        KC_DeskSplash(GetTime() - APP.started);
        KC_SpaceDrawCursor();
    EndDrawing();
}
// < FRAME

// > SHORTCUTS
// F-keys and Ctrl+` always; the other shortcuts only when the keyboard is
// not with a terminal, which takes every key
void KC_DeskShortcuts(void)
{
    bool ctrl = KC_CtrlDown(), shift = KC_ShiftDown();
    bool in_terminal = KC_AppTerminalFocused();
    if (IsKeyPressed(KEY_F5) && shift)  KC_AppStop();
    else if (IsKeyPressed(KEY_F5))      KC_AppRunCommand(EKC_Cmd_Run);
    if (IsKeyPressed(KEY_F6))           KC_AppRunCommand(EKC_Cmd_Test);
    if (IsKeyPressed(KEY_F7))           KC_AppRunCommand(EKC_Cmd_Build);
    if (IsKeyPressed(KEY_F11))          KC_DeskToggleFullscreen();
    if (ctrl && IsKeyPressed(KEY_GRAVE)) {
        if (in_terminal) APP.editor_focus_request = true;
        else { APP.term_focus_request = true; KC_AppShowWindow(EKC_Win_Terminal); }
    }
    if (in_terminal || !ctrl) return;
    if (IsKeyPressed(KEY_S) && shift)   KC_AppSaveAll();
    else if (IsKeyPressed(KEY_S))       KC_AppSaveDoc(APP.doc_selected);
    if (IsKeyPressed(KEY_O))            KC_SpaceOpenNewShip(NULL);
    if (IsKeyPressed(KEY_W) && APP.doc_selected >= 0) {
        if (APP.docs[APP.doc_selected].dirty) { APP.prompt = EKC_Prompt_CloseDoc; APP.prompt_doc = APP.doc_selected; }
        else KC_AppCloseDoc(APP.doc_selected);
    }
    if (KC_KeyRepeat(KEY_TAB) && APP.doc_count > 0) {
        KC_AppSelectDoc((APP.doc_selected + (shift ? APP.doc_count - 1 : 1)) % APP.doc_count);
        APP.editor_focus_request = true;
    }
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))        KC_DeskStepScale(1);
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))   KC_DeskStepScale(-1);
}
// < SHORTCUTS
#endif
// < MODULE: UI DESK
