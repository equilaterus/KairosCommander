#pragma once
// > MODULE: UI SPACE
// The two perspectives of Kairos Commander, drawn as a 1993 PC space
// simulator: pixel art at a logical resolution of about 640x480, scaled by a
// whole factor with nearest-neighbor.
//
//   Orbital   space, the Earth and a ship per session. A ship's distance comes
//             from its real task list (done / total); with no list it keeps a
//             high orbit and shows activity, never a made-up percentage. A
//             ship that waits for the user (a permission, the end of a turn)
//             flies a holding pattern. A click on a ship enters its cockpit.
//   Cockpit   the selected ship from inside: the Earth through the windshield
//             where the ship is, the main monitor (tasks, progress, activity,
//             the conversation, the instruction field, authorizations), the
//             instruments (worktree, build and test, processes, the run's
//             output) and eight physical buttons. CODE, DIFF and TERMINAL open
//             ImKairos windows over the cockpit; Escape or BACK go back.
//
// The art is in assets/space (docs/art.md, run/build-art.sh); its layout in
// assets/space/cockpit.ini. Sessions are KC_Session (_session.h): this module
// only draws them and keeps where each ship is drawn (KC_ShipView).
#include "_ui_diff.h"

#define KC_LOOK_WINDOWS     EGUI_ThemeColor_Gray
#define KC_LOOK_NAV         EGUI_ThemeColor_Gray
#define KC_LOOK_TERM        EGUI_ThemeColor_Abstractica
#define KC_LOOK_EDITOR      EGUI_ThemeColor_Abstractica

#define KC_SPACE_W          640     // Logical resolution of the art
#define KC_SPACE_H          480
#define KC_SPACE_MIN_H      450     // A shorter canvas crops the top of the art
#define KC_SPACE_DIR        "assets/space"
#define KC_SHIP_CELL        48
#define KC_BUTTON_W         64
#define KC_BUTTON_H         28
#define KC_LIGHT_CELL       12
#define KC_MAX_LIGHTS       16

// Text on the monitors: a CRT in amber and petrol
#define KC_CRT_BG           (Color){  10,  20,  22, 255 }
#define KC_CRT_TEXT         (Color){ 232, 168,  80, 255 }
#define KC_CRT_DIM          (Color){ 138, 104,  62, 255 }
#define KC_CRT_TEAL         (Color){  86, 178, 176, 255 }
#define KC_CRT_GREEN        (Color){ 132, 204, 110, 255 }
#define KC_CRT_RED          (Color){ 226,  84,  60, 255 }
#define KC_CRT_WHITE        (Color){ 236, 226, 206, 255 }
#define KC_HULL_COLOR       (Color){  24,  26,  28, 255 }

typedef enum {
    EKC_View_Orbital,
    EKC_View_Cockpit,
} EKC_View;

typedef enum {
    EKC_Button_Build,
    EKC_Button_Run,
    EKC_Button_Test,
    EKC_Button_Stop,
    EKC_Button_Code,
    EKC_Button_Diff,
    EKC_Button_Terminal,
    EKC_Button_Back,
    EKC_Button_Count
} EKC_Button;

// Where a ship is drawn: follows its session's state smoothly
typedef struct {
    bool            placed;
    float           angle;          // Around the Earth, radians
    float           radius;         // 0 low orbit .. 1 far
    float           hold;           // Phase of the holding pattern
    Vector2         position;       // Logical pixels, from the Earth's center
    Vector2         last;
    int             direction;      // Column in ships.png
    bool            behind;         // On the far side of the Earth
} KC_ShipView;

typedef struct {
    bool            loaded;
    Texture2D       space, earth, ships, thrust, cockpit, monitor_main, monitor_small, buttons, lights, cursor;
    Rectangle       earth_cells[4];
    int             earth_diameter[4];
    int             earth_count;
    // Layout of cockpit.png
    Rectangle       windshield, main_screen, screens[3];
    int             screen_count;
    Vector2         button_at[EKC_Button_Count];
    Vector2         light_at[KC_MAX_LIGHTS];
    int             light_count;
    Vector2         monitor_main_at, monitor_small_at[3];
    // The canvas
    RenderTexture2D canvas;
    int             scale, width, height;
    Vector2         offset;         // Of the canvas on the screen
    Vector2         mouse;          // In logical pixels
    bool            mouse_free;     // Not over an ImKairos window
    // Views
    EKC_View        view;
    KC_ShipView     ships_view[KC_MAX_SESSIONS];
    bool            windows_shown[EKC_Win_Count + 1];   // The IDE windows (and Diff) left open in the cockpit
    char            input[1024];    // The instruction field
    float           conversation_scroll;
    int             hovered_ship;
    double          last_time;
    // New ship window
    char            new_repo[KC_PATH_MAX];
    char            new_name[48];
    char            new_prompt[2048];
} KC_Space;

static KC_Space SPACE;

// > INDEX
void    KC_DeskOpenWindow(EKC_Win win);         // _ui_desk.h
void    KC_DeskOpenLauncher(bool show);
void    KC_SpaceLoad(void);
void    KC_SpaceUnload(void);
// Logical canvas for the window size; the mouse in it
void    KC_SpaceBegin(void);
void    KC_SpaceDraw(void);                     // Into the canvas: the view
void    KC_SpacePresent(void);                  // The canvas on the screen
void    KC_SpaceDrawCursor(void);
void    KC_SpaceEnterCockpit(int session);
void    KC_SpaceEnterOrbital(void);
void    KC_SpaceOpenNewShip(const char *repo);
void    KC_SpaceButton(EKC_Button button);      // What a cockpit button does
Rectangle KC_SpaceShipRect(int session);        // Where a ship is, on the screen
Rectangle KC_SpaceButtonRect(EKC_Button button);// Where a cockpit button is, on the screen
void    KC_NewShipContents(GUI_Window *window);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_BUTTON_LABELS[EKC_Button_Count] = { "BUILD", "RUN", "TEST", "STOP", "CODE", "DIFF", "TERMINAL", "BACK" };
// Colorway of each button in buttons.png: gray, petrol, orange, red
static const int KC_BUTTON_COLORWAY[EKC_Button_Count] = { 1, 1, 1, 3, 0, 0, 0, 2 };

// > ART
static Texture2D KC_SpaceTexture(const char *name)
{
    const char *path = TextFormat("%s/%s", KC_SPACE_DIR, name);
    Texture2D texture = FileExists(path) ? LoadTexture(path) : (Texture2D){ 0 };
    if (IsTextureValid(texture)) SetTextureFilter(texture, TEXTURE_FILTER_POINT);
    return texture;
}

static void KC_LayoutEntry(const char *section, const char *key, const char *value, void *user)
{
    (void)user;
    Rectangle rect = { 0 };
    int count = sscanf(value, "%f %f %f %f", &rect.x, &rect.y, &rect.width, &rect.height);
    Vector2 at = { rect.x, rect.y };
    if (strcmp(section, "windshield") == 0 && count == 4)   SPACE.windshield = rect;
    if (strcmp(section, "main_screen") == 0 && count == 4)  SPACE.main_screen = rect;
    if (strncmp(section, "screen", 6) == 0 && count == 4) {
        int index = atoi(section + 6) - 1;
        if (index >= 0 && index < 3) {
            SPACE.screens[index] = rect;
            if (index + 1 > SPACE.screen_count) SPACE.screen_count = index + 1;
        }
    }
    if (strcmp(section, "buttons") == 0 && key[0] == 'b' && count >= 2) {
        int index = atoi(key + 1) - 1;
        if (index >= 0 && index < EKC_Button_Count) SPACE.button_at[index] = at;
    }
    if (strcmp(section, "lights") == 0 && key[0] == 'l' && count >= 2) {
        int index = atoi(key + 1) - 1;
        if (index >= 0 && index < KC_MAX_LIGHTS) {
            SPACE.light_at[index] = at;
            if (index + 1 > SPACE.light_count) SPACE.light_count = index + 1;
        }
    }
    if (strcmp(section, "monitor_main") == 0 && count >= 2) SPACE.monitor_main_at = at;
    if (strcmp(section, "monitor_small") == 0 && key[0] == 's' && count >= 2) {
        int index = atoi(key + 1) - 1;
        if (index >= 0 && index < 3) SPACE.monitor_small_at[index] = at;
    }
}

// earth.ini: a section per scale, smallest first, with `rect` and `diameter`
static void KC_EarthEntry(const char *section, const char *key, const char *value, void *user)
{
    static char last[64];
    (void)user;
    if (strcmp(section, last) != 0 && (strcmp(key, "rect") == 0 || strcmp(key, "diameter") == 0)) {
        if (SPACE.earth_count == 4) return;
        snprintf(last, sizeof(last), "%s", section);
        SPACE.earth_count++;
    }
    if (SPACE.earth_count == 0 || strcmp(section, last) != 0) return;
    int index = SPACE.earth_count - 1;
    Rectangle rect;
    if (strcmp(key, "rect") == 0 && sscanf(value, "%f %f %f %f", &rect.x, &rect.y, &rect.width, &rect.height) == 4)
        SPACE.earth_cells[index] = rect;
    if (strcmp(key, "diameter") == 0) SPACE.earth_diameter[index] = atoi(value);
}

void KC_SpaceLoad(void)
{
    // The layout the art asks for (docs/tasks/space-art.md), unless cockpit.ini says otherwise
    SPACE.windshield    = (Rectangle){ 0, 0, 640, 200 };
    SPACE.main_screen   = (Rectangle){ 170, 232, 300, 210 };
    SPACE.screens[0]    = (Rectangle){ 12, 250, 150, 110 };
    SPACE.screens[1]    = (Rectangle){ 478, 250, 150, 110 };
    SPACE.screen_count  = 2;
    for (int i = 0; i < EKC_Button_Count; i++) SPACE.button_at[i] = (Vector2){ 6.0f + i * 79, 448 };
    KC_IniRead(KC_SPACE_DIR "/cockpit.ini", KC_LayoutEntry, NULL);
    // Four Earths in a row, each its diameter and 8 px wide
    static const int diameters[4] = { 48, 96, 192, 320 };
    float x = 0;
    for (int i = 0; i < 4; i++) {
        SPACE.earth_diameter[i] = diameters[i];
        SPACE.earth_cells[i]    = (Rectangle){ x, 0, (float)diameters[i] + 8, 328 };
        x += diameters[i] + 8;
    }
    SPACE.earth_count = 0;
    KC_IniRead(KC_SPACE_DIR "/earth.ini", KC_EarthEntry, NULL);
    if (SPACE.earth_count < 4) {
        for (int i = 0; i < 4; i++) SPACE.earth_diameter[i] = diameters[i];
        SPACE.earth_count = 4;
    }
    SPACE.space         = KC_SpaceTexture("space.png");
    SPACE.earth         = KC_SpaceTexture("earth.png");
    SPACE.ships         = KC_SpaceTexture("ships.png");
    SPACE.thrust        = KC_SpaceTexture("thrust.png");
    SPACE.cockpit       = KC_SpaceTexture("cockpit.png");
    SPACE.monitor_main  = KC_SpaceTexture("monitor_main.png");
    SPACE.monitor_small = KC_SpaceTexture("monitor_small.png");
    SPACE.buttons       = KC_SpaceTexture("buttons.png");
    SPACE.lights        = KC_SpaceTexture("lights.png");
    SPACE.cursor        = KC_SpaceTexture("cursor.png");
    SPACE.loaded        = IsTextureValid(SPACE.space) && IsTextureValid(SPACE.cockpit);
    SPACE.hovered_ship  = -1;
    if (!SPACE.loaded) fprintf(stderr, "Kairos Commander: the art of %s is missing (run/build-art.sh)\n", KC_SPACE_DIR);
}

void KC_SpaceUnload(void)
{
    Texture2D *textures[] = { &SPACE.space, &SPACE.earth, &SPACE.ships, &SPACE.thrust, &SPACE.cockpit,
        &SPACE.monitor_main, &SPACE.monitor_small, &SPACE.buttons, &SPACE.lights, &SPACE.cursor };
    for (size_t i = 0; i < sizeof(textures) / sizeof(textures[0]); i++)
        if (IsTextureValid(*textures[i])) UnloadTexture(*textures[i]);
    if (IsRenderTextureValid(SPACE.canvas)) UnloadRenderTexture(SPACE.canvas);
}
// < ART

// > PIXEL TEXT
// The monitors' text, in the font of the settings: raylib's own pixel font
// (10 px, ASCII: typographic characters from Claude become their ASCII
// look-alikes) or Unifont (8x16, every character)
#define KC_PIX_LINE     (APP.settings.pixel_font ? 11 : 16)

static KC_Mono KC_PixMono(void)
{
    KC_Mono mono = APP.mono;
    KC_MonoSetScale(&mono, 1);
    mono.pixel = false;
    return mono;
}

static void KC_PixAscii(const char *text, char *out, size_t size)
{
    size_t at = 0;
    char letter[2] = { 0, 0 };
    if (!APP.settings.pixel_font) {
        // Unifont has them all: only tabs and returns become spaces
        for (const char *p = text; *p != '\0' && at + 1 < size; p++) out[at++] = (*p == '\t' || *p == '\r') ? ' ' : *p;
        out[at] = '\0';
        return;
    }
    for (const unsigned char *p = (const unsigned char *)text; *p != '\0' && at + 4 < size; ) {
        if (*p < 0x80) { out[at++] = (*p == '\t' || *p == '\r') ? ' ' : (char)*p; p++; continue; }
        int codepoint = 0, bytes = 1;
        codepoint = GetCodepointNext((const char *)p, &bytes);
        p += bytes > 0 ? bytes : 1;
        const char *same = NULL;
        switch (codepoint) {
        case 0x2014: case 0x2013: case 0x2212: same = "-"; break;
        case 0x2018: case 0x2019: same = "'"; break;
        case 0x201C: case 0x201D: same = "\""; break;
        case 0x2026: same = "..."; break;
        case 0x2192: same = "->"; break;
        case 0x276F: case 0x203A: case 0x25B8: case 0x25B6: same = ">"; break;
        case 0x2190: same = "<-"; break;
        case 0x2022: case 0x00B7: same = "*"; break;
        case 0x2713: case 0x2714: same = "v"; break;
        case 0x00A0: same = " "; break;
        default: same = codepoint >= 0xC0 && codepoint < 0x100 ? NULL : "?"; break;
        }
        if (same == NULL) {     // Latin letters with accents: the letter
            static const char *latin = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
            letter[0] = latin[codepoint - 0xC0];
            same = letter;
        }
        for (const char *c = same; *c && at + 1 < size; c++) out[at++] = *c;
    }
    out[at] = '\0';
}

// Width of text already through KC_PixAscii
static float KC_PixWidth(const char *ascii)
{
    if (APP.settings.pixel_font) return MeasureTextEx(GetFontDefault(), ascii, 10, 1).x;
    float width = 0;
    for (const char *p = ascii; *p != '\0'; ) {
        int bytes = 0;
        width += 8.0f * KC_MonoWidth(GetCodepointNext(p, &bytes));
        p += bytes > 0 ? bytes : 1;
    }
    return width;
}

static void KC_PixDraw(const char *ascii, float x, float y, Color color)
{
    if (APP.settings.pixel_font) {
        DrawTextEx(GetFontDefault(), ascii, (Vector2){ floorf(x), floorf(y) }, 10, 1, color);
    } else {
        KC_Mono mono = KC_PixMono();
        KC_MonoText(&mono, ascii, floorf(x), floorf(y) - 3, 1e9f, color);
    }
}

// Bytes of the UTF-8 character at `p`
static int KC_PixCharBytes(const char *p)
{
    unsigned char c = (unsigned char)*p;
    return c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
}

// Text on one line, cut to `max_width` (0: no limit); returns its width
static float KC_PixText(const char *text, float x, float y, float max_width, Color color)
{
    char ascii[512];
    KC_PixAscii(text, ascii, sizeof(ascii));
    for (char *p = ascii; *p; p++) if (*p == '\n') *p = ' ';     // One line
    if (max_width > 0) {
        size_t length = strlen(ascii);
        while (length > 0 && KC_PixWidth(ascii) > max_width) {
            while (length > 0 && (ascii[length - 1] & 0xC0) == 0x80) length--;     // Whole characters
            ascii[--length] = '\0';
        }
    }
    KC_PixDraw(ascii, x, y, color);
    return KC_PixWidth(ascii);
}

static void KC_PixCentered(const char *text, Rectangle box, Color color)
{
    char ascii[128];
    KC_PixAscii(text, ascii, sizeof(ascii));
    float width = KC_PixWidth(ascii);
    KC_PixDraw(ascii, floorf(box.x + (box.width - width) / 2), floorf(box.y + (box.height - 8) / 2), color);
}

// Word-wrapped text: calls `line` for each line; returns the count
static int KC_PixWrap(const char *text, float width, void (*line)(const char *, int, void *), void *user)
{
    static char ascii[4096];
    KC_PixAscii(text, ascii, sizeof(ascii));
    int count = 0;
    char *p = ascii;
    while (*p != '\0') {
        char row[512];
        int length = 0, cut = -1;
        while (p[length] != '\0' && p[length] != '\n' && length < 500) {
            int bytes = KC_PixCharBytes(p + length);
            memcpy(row + length, p + length, (size_t)bytes);
            row[length + bytes] = '\0';
            if (KC_PixWidth(row) > width) break;
            if (p[length] == ' ') cut = length;
            length += bytes;
        }
        bool full = p[length] != '\0' && p[length] != '\n';
        if (full && cut > 0) length = cut;
        if (length == 0 && full) length = KC_PixCharBytes(p);
        row[length] = '\0';
        if (line != NULL) line(row, count, user);
        count++;
        p += length;
        if (*p == '\n' || (full && *p == ' ')) p++;
    }
    return count;
}

// The font of the terminals, the explorer and the monitors: pixel or Unifont
static void KC_SpaceToggleFont(void)
{
    APP.settings.pixel_font = !APP.settings.pixel_font;
    APP.mono.pixel          = APP.settings.pixel_font;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, "Font: %s", APP.settings.pixel_font ? "pixel (raylib)" : "Unifont");
}
// < PIXEL TEXT

// > CANVAS
void KC_SpaceBegin(void)
{
    int width = GetScreenWidth(), height = GetScreenHeight();
    int scale = (int)fminf((float)width / KC_SPACE_W, (float)height / KC_SPACE_MIN_H);
    if (scale < 1) scale = 1;
    int canvas_w = width / scale, canvas_h = height / scale;
    if (!IsRenderTextureValid(SPACE.canvas) || SPACE.canvas.texture.width != canvas_w || SPACE.canvas.texture.height != canvas_h) {
        if (IsRenderTextureValid(SPACE.canvas)) UnloadRenderTexture(SPACE.canvas);
        SPACE.canvas = LoadRenderTexture(canvas_w, canvas_h);
        SetTextureFilter(SPACE.canvas.texture, TEXTURE_FILTER_POINT);
    }
    SPACE.scale     = scale;
    SPACE.width     = canvas_w;
    SPACE.height    = canvas_h;
    SPACE.offset    = (Vector2){ (float)((width - canvas_w * scale) / 2), (float)((height - canvas_h * scale) / 2) };
    Vector2 mouse   = GetMousePosition();
    SPACE.mouse     = (Vector2){ floorf((mouse.x - SPACE.offset.x) / scale), floorf((mouse.y - SPACE.offset.y) / scale) };
    // Over an ImKairos window (as last drawn), the cockpit does not take the mouse
    SPACE.mouse_free = !GUI_IsCursorOverOverlay();
    for (int z = 0; z < GUI_CountWindows() && SPACE.mouse_free; z++) {
        GUI_Window *window = GUI_GetWindowByZindex(z);
        if (window != NULL && !window->minimized && CheckCollisionPointRec(mouse, window->shape)) SPACE.mouse_free = false;
    }
}

void KC_SpacePresent(void)
{
    Rectangle source = { 0, 0, (float)SPACE.width, -(float)SPACE.height };
    Rectangle dest   = { SPACE.offset.x, SPACE.offset.y, (float)(SPACE.width * SPACE.scale), (float)(SPACE.height * SPACE.scale) };
    DrawTexturePro(SPACE.canvas.texture, source, dest, (Vector2){ 0, 0 }, 0, WHITE);
}

void KC_SpaceDrawCursor(void)
{
    if (!IsTextureValid(SPACE.cursor) || !SPACE.mouse_free || GUI_IsCursorOverGui()) {
        GUI_DrawCursor();
        return;
    }
    Vector2 mouse = GetMousePosition();
    DrawTextureEx(SPACE.cursor, (Vector2){ floorf(mouse.x), floorf(mouse.y) }, 0, (float)SPACE.scale, WHITE);
}

static bool KC_SpaceOver(Rectangle rect)
{
    return SPACE.mouse_free && CheckCollisionPointRec(SPACE.mouse, rect);
}

static bool KC_SpaceClicked(Rectangle rect)
{
    return KC_SpaceOver(rect) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static Rectangle KC_SpaceToScreen(Rectangle rect)
{
    float s = (float)SPACE.scale;
    return (Rectangle){ SPACE.offset.x + rect.x * s, SPACE.offset.y + rect.y * s, rect.width * s, rect.height * s };
}
// < CANVAS

// > BACKGROUND
// Stars where the canvas is wider or taller than the art, from a hash: the
// same every frame
static void KC_SpaceStars(Rectangle except)
{
    static const Color colors[] = { { 90, 96, 110, 255 }, { 150, 150, 160, 255 }, { 200, 186, 160, 255 }, { 120, 140, 160, 255 } };
    int count = SPACE.width * SPACE.height / 900;
    uint32_t seed = 2166136261u;
    for (int i = 0; i < count; i++) {
        seed = seed * 1664525u + 1013904223u;
        int x = (int)(seed % (uint32_t)SPACE.width);
        seed = seed * 1664525u + 1013904223u;
        int y = (int)(seed % (uint32_t)SPACE.height);
        if (CheckCollisionPointRec((Vector2){ (float)x, (float)y }, except)) continue;
        DrawPixel(x, y, colors[(seed >> 8) % 4]);
    }
}

static void KC_SpaceBackground(void)
{
    ClearBackground(BLACK);
    Rectangle art = { (float)((SPACE.width - KC_SPACE_W) / 2), (float)((SPACE.height - KC_SPACE_H) / 2), KC_SPACE_W, KC_SPACE_H };
    KC_SpaceStars(art);
    if (IsTextureValid(SPACE.space)) DrawTexture(SPACE.space, (int)art.x, (int)art.y, WHITE);
}

// The Earth of the scale nearest to `diameter`, centered at `center`
static void KC_SpaceEarth(Vector2 center, int diameter)
{
    if (!IsTextureValid(SPACE.earth)) return;
    int best = 0;
    for (int i = 1; i < SPACE.earth_count; i++)
        if (abs(SPACE.earth_diameter[i] - diameter) < abs(SPACE.earth_diameter[best] - diameter)) best = i;
    Rectangle cell = SPACE.earth_cells[best];
    DrawTextureRec(SPACE.earth, cell, (Vector2){ floorf(center.x - cell.width / 2), floorf(center.y - cell.height / 2) }, WHITE);
}

static int KC_SpaceEarthDiameter(void)
{
    return SPACE.height >= 440 && SPACE.width >= 600 ? 192 : 96;
}
// < BACKGROUND

// > SHIPS
static Color KC_ShipStateColor(EKC_Ship state)
{
    switch (state) {
    case EKC_Ship_Working:      return KC_CRT_TEAL;
    case EKC_Ship_Permission:   return KC_CRT_RED;
    case EKC_Ship_Waiting:
    case EKC_Ship_Ready:        return KC_CRT_TEXT;
    case EKC_Ship_Failed:       return KC_CRT_RED;
    case EKC_Ship_Launching:    return KC_CRT_WHITE;
    default:                    return KC_CRT_DIM;
    }
}

// The orbit a session's state asks for: 0 low .. 1 far. With a task list,
// done / total; without one it stays high (no progress is made up).
static float KC_ShipTargetRadius(const KC_Session *session)
{
    int done, total;
    KC_SessionProgress(session, &done, &total);
    if (session->state == EKC_Ship_Failed || session->state == EKC_Ship_Launching) return 1.0f;
    if (total > 0) return 0.95f - 0.95f * (float)done / (float)total;
    return session->state == EKC_Ship_Dormant ? 1.0f : 0.85f;
}

// The ellipse of the orbits around the Earth's center, in logical pixels
static Vector2 KC_OrbitSize(float radius)
{
    float earth = KC_SpaceEarthDiameter() / 2.0f;
    float far_x = SPACE.width * 0.46f, far_y = SPACE.height * 0.34f;
    float near_x = earth + 34, near_y = earth * 0.55f + 30;
    return (Vector2){ near_x + (far_x - near_x) * radius, near_y + (far_y - near_y) * radius };
}

static void KC_ShipsUpdate(float dt)
{
    for (int i = 0; i < APP.session_count; i++) {
        KC_Session *session = &APP.sessions[i];
        KC_ShipView *ship = &SPACE.ships_view[i];
        if (!ship->placed) {
            // New ships appear far away, each at its own angle
            ship->placed    = true;
            ship->angle     = 2.4f * i + (float)(KC_Hash(session->id, strlen(session->id)) % 60) / 100.0f;
            ship->radius    = 1.0f;
            ship->direction = 0;
        }
        float target = KC_ShipTargetRadius(session);
        // Slow, as a ship: minutes to change orbit
        ship->radius += (target - ship->radius) * fminf(1, dt * 0.08f);
        bool holding = KC_SessionWaitsForUser(session);
        float speed = session->state == EKC_Ship_Working ? 0.035f : session->state == EKC_Ship_Launching ? 0.025f : 0.008f;
        if (!holding) ship->angle += speed * dt / sqrtf(0.35f + ship->radius);
        ship->hold += (holding ? 0.3f : 0.0f) * dt;
        Vector2 size = KC_OrbitSize(ship->radius);
        Vector2 anchor = { cosf(ship->angle) * size.x, sinf(ship->angle) * size.y };
        // Holding pattern: a small loop around where it stopped
        if (holding) {
            anchor.x += cosf(ship->hold) * 16 - 16;
            anchor.y += sinf(ship->hold) * 7;
        }
        // Working without a task list: a slow breathing of the orbit shows activity
        if (session->state == EKC_Ship_Working && session->task_count == 0) {
            float breath = sinf((float)GetTime() * 0.25f + i) * 0.04f;
            anchor.x *= 1 + breath;
            anchor.y *= 1 + breath;
        }
        ship->last      = ship->position;
        ship->position  = anchor;
        ship->behind    = anchor.y < 0;
        Vector2 velocity = Vector2Subtract(ship->position, ship->last);
        if (Vector2Length(velocity) > 0.02f) {
            float heading = atan2f(-velocity.y, velocity.x);
            ship->direction = ((int)lroundf(heading / (PI / 4)) + 8) % 8;
        }
    }
}

static Vector2 KC_OrbitalCenter(void)
{
    return (Vector2){ floorf(SPACE.width / 2.0f), floorf(SPACE.height / 2.0f + 8) };
}

Rectangle KC_SpaceShipRect(int index)
{
    Vector2 center = Vector2Add(KC_OrbitalCenter(), SPACE.ships_view[index].position);
    Rectangle rect = { floorf(center.x - KC_SHIP_CELL / 2.0f), floorf(center.y - KC_SHIP_CELL / 2.0f), KC_SHIP_CELL, KC_SHIP_CELL };
    return KC_SpaceToScreen(rect);
}

static void KC_ShipDraw(int index, bool hovered)
{
    KC_Session *session = &APP.sessions[index];
    KC_ShipView *ship = &SPACE.ships_view[index];
    Vector2 center = Vector2Add(KC_OrbitalCenter(), ship->position);
    Vector2 corner = { floorf(center.x - KC_SHIP_CELL / 2.0f), floorf(center.y - KC_SHIP_CELL / 2.0f) };
    int hull = session->hull % 3;
    bool engines = session->state == EKC_Ship_Working || session->state == EKC_Ship_Launching || KC_SessionWaitsForUser(session);
    if (engines && IsTextureValid(SPACE.thrust)) {
        int frame = (int)(GetTime() * (session->state == EKC_Ship_Working ? 8 : 4) + index) % 4;
        Rectangle cell = { (float)ship->direction * KC_SHIP_CELL, (float)(hull * 4 + frame) * KC_SHIP_CELL, KC_SHIP_CELL, KC_SHIP_CELL };
        DrawTextureRec(SPACE.thrust, cell, corner, WHITE);
    }
    if (IsTextureValid(SPACE.ships)) {
        Rectangle cell = { (float)ship->direction * KC_SHIP_CELL, (float)hull * KC_SHIP_CELL, KC_SHIP_CELL, KC_SHIP_CELL };
        DrawTextureRec(SPACE.ships, cell, corner, session->state == EKC_Ship_Dormant ? (Color){ 150, 150, 150, 255 } : WHITE);
    } else {
        DrawRectangle((int)center.x - 4, (int)center.y - 2, 8, 4, KC_CRT_WHITE);
    }

    // Brackets when the mouse is over it or it is the selected one
    bool selected = index == APP.session;
    if (hovered || selected) {
        Color color = hovered ? KC_CRT_TEXT : KC_CRT_DIM;
        Rectangle box = { corner.x + 4, corner.y + 6, KC_SHIP_CELL - 8, KC_SHIP_CELL - 12 };
        for (int c = 0; c < 4; c++) {
            float x = c % 2 ? box.x + box.width - 5 : box.x, y = c / 2 ? box.y + box.height - 1 : box.y;
            DrawRectangle((int)x, (int)y, 5, 1, color);
            DrawRectangle(c % 2 ? (int)(box.x + box.width - 1) : (int)box.x, c / 2 ? (int)(box.y + box.height - 5) : (int)box.y, 1, 5, color);
        }
    }

    // Name, task and state, discreetly beside it
    int done, total;
    KC_SessionProgress(session, &done, &total);
    const char *state = KC_ShipStateName(session->state);
    bool blink = KC_SessionWaitsForUser(session) && fmod(GetTime(), 1.0) < 0.5;
    char line[160];
    if (total > 0) snprintf(line, sizeof(line), "%s  %d/%d", state, done, total);
    else snprintf(line, sizeof(line), "%s", state);
    float x = corner.x + KC_SHIP_CELL - 4, y = corner.y + 8;
    float width = 150;
    if (x + width > SPACE.width) x = corner.x + 4 - width;
    KC_PixText(session->name, x, y, width, hovered ? KC_CRT_WHITE : KC_CRT_TEXT);
    KC_PixText(KC_SessionCurrentTask(session), x, y + KC_PIX_LINE, width, KC_CRT_DIM);
    KC_PixText(line, x, y + 2 * KC_PIX_LINE, width, blink ? KC_CRT_WHITE : KC_ShipStateColor(session->state));
}
// < SHIPS

// > BUTTONS
// A physical button of the art: its cap in the state the mouse gives it, the
// label drawn on it. True when clicked.
static bool KC_PixButton(Rectangle rect, int colorway, const char *label, bool lit)
{
    bool over       = KC_SpaceOver(rect);
    bool pressed    = over && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    int state       = pressed ? 2 : (over || lit) ? 1 : 0;
    if (IsTextureValid(SPACE.buttons)) {
        Rectangle cell = { (float)colorway * KC_BUTTON_W, (float)state * KC_BUTTON_H, KC_BUTTON_W, KC_BUTTON_H };
        DrawTextureRec(SPACE.buttons, cell, (Vector2){ rect.x, rect.y }, WHITE);
    } else {
        DrawRectangleRec(rect, (Color){ 60, 64, 68, 255 });
        DrawRectangleLinesEx(rect, 1, (Color){ 20, 22, 24, 255 });
    }
    Rectangle face = { rect.x, rect.y + (pressed ? 1 : 0), rect.width, rect.height - 3 };
    KC_PixCentered(label, (Rectangle){ face.x + 1, face.y + 1, face.width, face.height }, (Color){ 16, 16, 18, 200 });
    KC_PixCentered(label, face, colorway == 0 ? KC_CRT_WHITE : (Color){ 250, 236, 210, 255 });
    return over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static Vector2 KC_CockpitOrigin(void)
{
    return (Vector2){ (float)((SPACE.width - KC_SPACE_W) / 2), (float)(SPACE.height - KC_SPACE_H) };
}

static Rectangle KC_CockpitRect(Rectangle rect)
{
    Vector2 origin = KC_CockpitOrigin();
    return (Rectangle){ origin.x + rect.x, origin.y + rect.y, rect.width, rect.height };
}

Rectangle KC_SpaceButtonRect(EKC_Button button)
{
    Vector2 at = SPACE.button_at[button];
    return KC_SpaceToScreen(KC_CockpitRect((Rectangle){ at.x, at.y, KC_BUTTON_W, KC_BUTTON_H }));
}

static void KC_SpaceToggleWindow(int id, void (*open)(void))
{
    GUI_Window *window = GUI_GetWindow(id);
    if (window == NULL)                         open();
    else if (window->minimized)                 { GUI_RestoreWindow(id); GUI_RaiseWindow(id); }
    else if (GUI_GetWindowZ(id) == GUI_CountWindows() - 1) GUI_MinimizeWindow(id);
    else                                        GUI_RaiseWindow(id);
}

static void KC_SpaceOpenEditor(void)
{
    KC_DeskOpenWindow(EKC_Win_Explorer);
    KC_DeskOpenWindow(EKC_Win_Editor);
    GUI_RaiseWindow(KC_WIN_ID(EKC_Win_Editor));
}

static void KC_SpaceOpenTerminal(void)
{
    KC_DeskOpenWindow(EKC_Win_Terminal);
    GUI_RaiseWindow(KC_WIN_ID(EKC_Win_Terminal));
}

static void KC_SpaceOpenDiff(void)
{
    GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_DIFF_ID, KC_DiffContents);
    opt.title           = "Diff";
    opt.colors          = KC_LOOK_EDITOR;
    opt.shape           = (Rectangle){ GetScreenWidth() * 0.12f, GetScreenHeight() * 0.08f, GetScreenWidth() * 0.76f, GetScreenHeight() * 0.72f };
    GUI_OpenWindowOpt(opt);
    GUI_RaiseWindow(KC_DIFF_ID);
    KC_DiffRefresh();
}

void KC_SpaceButton(EKC_Button button)
{
    KC_Session *session = KC_AppSession();
    switch (button) {
    case EKC_Button_Build:  if (session) KC_AppRunCommand(EKC_Cmd_Build); break;
    case EKC_Button_Run:    if (session) KC_AppRunCommand(EKC_Cmd_Run); break;
    case EKC_Button_Test:   if (session) KC_AppRunCommand(EKC_Cmd_Test); break;
    case EKC_Button_Stop:   if (session) KC_AppStop(); break;
    case EKC_Button_Code: {
        GUI_Window *editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
        bool visible = editor != NULL && !editor->minimized;
        KC_SpaceToggleWindow(KC_WIN_ID(EKC_Win_Editor), KC_SpaceOpenEditor);
        GUI_Window *explorer = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
        editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
        if (explorer != NULL && editor != NULL && editor->minimized != explorer->minimized) {
            if (editor->minimized) GUI_MinimizeWindow(explorer->id);
            else GUI_RestoreWindow(explorer->id);
        }
        if (!visible && editor != NULL && !editor->minimized) APP.editor_focus_request = APP.doc_count > 0;
        break;
    }
    case EKC_Button_Diff:       KC_SpaceToggleWindow(KC_DIFF_ID, KC_SpaceOpenDiff); break;
    case EKC_Button_Terminal:
        KC_SpaceToggleWindow(KC_WIN_ID(EKC_Win_Terminal), KC_SpaceOpenTerminal);
        if (session != NULL && session->term >= 0) {
            for (int i = 0; i < APP.term_count; i++)
                if (APP.term_order[i] == session->term && GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal)) != NULL
                    && !GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal))->minimized && APP.term_selected != i) {
                    APP.term_selected       = i;
                    APP.term_focus_request  = true;
                }
        }
        break;
    case EKC_Button_Back:       KC_SpaceEnterOrbital(); break;
    default: break;
    }
}
// < BUTTONS

// > VIEWS
static void KC_SpaceSetWindows(bool show)
{
    APP.windows_hidden = !show;
    static const int ids[EKC_Win_Count + 1] = { KC_WIN_ID(EKC_Win_Explorer), KC_WIN_ID(EKC_Win_Editor), KC_WIN_ID(EKC_Win_Terminal), KC_DIFF_ID };
    for (int i = 0; i < EKC_Win_Count + 1; i++) {
        GUI_Window *window = GUI_GetWindow(ids[i]);
        if (window == NULL) { if (!show) SPACE.windows_shown[i] = false; continue; }
        if (show && SPACE.windows_shown[i]) GUI_RestoreWindow(ids[i]);
        if (!show) {
            SPACE.windows_shown[i] = !window->minimized;
            GUI_MinimizeWindow(ids[i]);
        }
    }
}

void KC_SpaceEnterCockpit(int index)
{
    if (index < 0 || index >= APP.session_count) return;
    bool other = index != APP.session;
    KC_AppEnterSession(index);
    if (APP.windows_hidden) KC_SpaceSetWindows(true);
    SPACE.view = EKC_View_Cockpit;
    if (other) SPACE.conversation_scroll = 0;
    GUI_MinimizeWindow(KC_NEW_SHIP_ID);
    GUI_SetFocus(NULL);
}

void KC_SpaceEnterOrbital(void)
{
    if (!APP.windows_hidden) KC_SpaceSetWindows(false);
    SPACE.view = EKC_View_Orbital;
    GUI_SetFocus(NULL);
}

void KC_SpaceOpenNewShip(const char *repo)
{
    if (repo != NULL) snprintf(SPACE.new_repo, sizeof(SPACE.new_repo), "%s", repo);
    else if (SPACE.new_repo[0] == '\0' && APP.history.last[0] != '\0') snprintf(SPACE.new_repo, sizeof(SPACE.new_repo), "%s", APP.history.last);
    GUI_Window *window = GUI_GetWindow(KC_NEW_SHIP_ID);
    if (window == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_NEW_SHIP_ID, KC_NewShipContents);
        opt.title           = "New ship";
        opt.colors          = KC_LOOK_WINDOWS;
        opt.focused_face    = true;
        float width = fminf(760, GetScreenWidth() - 40.0f), height = fminf(520, GetScreenHeight() - 80.0f);
        opt.shape           = (Rectangle){ (GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2, width, height };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_NEW_SHIP_ID);
    GUI_RaiseWindow(KC_NEW_SHIP_ID);
    GUI_SetFocus(SPACE.new_prompt);
}

void KC_NewShipContents(GUI_Window *window)
{
    (void)window;
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "A ship is a Claude Code session in its own git worktree of the project.");
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Project");
    GUI_Input(GUI_MakeBox(GUI_GridNextXn(4)), SPACE.new_repo, SPACE.new_repo, sizeof(SPACE.new_repo), EGUI_Input_Text);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Browse...", NULL)) {
        if (SPACE.new_repo[0] != '\0' && DirectoryExists(SPACE.new_repo)) snprintf(APP.browse_dir, sizeof(APP.browse_dir), "%s", SPACE.new_repo);
        KC_DeskOpenLauncher(true);
    }
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Name");
    GUI_Input(GUI_MakeBox(GUI_GridNextXn(5)), SPACE.new_name, SPACE.new_name, sizeof(SPACE.new_name), EGUI_Input_Text);
    GUI_GridForCols(6, KC_ROW_H);
    // The first prompt for Claude Code, in lines: Enter is a new line, Ctrl+Enter launches
    GUI_GridForCols(6, KC_ROW_H * 6);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Prompt");
    GUI_Input(GUI_MakeBox(GUI_GridNextXn(5)), SPACE.new_prompt, SPACE.new_prompt, sizeof(SPACE.new_prompt), EGUI_Input_Multi);
    bool in_lines = GUI_IsFocused(SPACE.new_prompt);
    bool enter = (in_lines || GUI_IsFocused(SPACE.new_name) || GUI_IsFocused(SPACE.new_repo)) && IsKeyPressed(KEY_ENTER)
              && (!in_lines || KC_CtrlDown());
    GUI_GridForCols(6, KC_ROW_H);
    GUI_GridNextXn(4);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL)) GUI_MinimizeWindow(KC_NEW_SHIP_ID);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Launch", NULL) || enter) {
        if (KC_AppNewSession(SPACE.new_repo, SPACE.new_name, SPACE.new_prompt)) {
            SPACE.new_name[0]    = '\0';
            SPACE.new_prompt[0] = '\0';
            GUI_MinimizeWindow(KC_NEW_SHIP_ID);
            GUI_SetFocus(NULL);
        }
    }
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Recent projects:");
    for (int i = 0; i < APP.history.count; i++) {
        const char *path = APP.history.items[i].path;
        GUI_GridForCols(8, KC_ROW_H);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextXn(2)), KC_Basename(path), NULL)) snprintf(SPACE.new_repo, sizeof(SPACE.new_repo), "%s", path);
        GUI_Text(GUI_MakeBox(GUI_GridNextXn(6)), path);
    }
}

static void KC_OrbitalView(float dt)
{
    KC_SpaceBackground();
    KC_ShipsUpdate(dt);
    Vector2 center = KC_OrbitalCenter();
    // The ship under the mouse: the nearest one's cell
    SPACE.hovered_ship = -1;
    float best = 1e9f;
    for (int i = 0; i < APP.session_count; i++) {
        Vector2 at = Vector2Add(center, SPACE.ships_view[i].position);
        float distance = Vector2Distance(at, SPACE.mouse);
        if (SPACE.mouse_free && distance < 20 && distance < best) { best = distance; SPACE.hovered_ship = i; }
    }
    // The far side first, then the Earth, then the near side
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) KC_SpaceEarth(center, KC_SpaceEarthDiameter());
        for (int i = 0; i < APP.session_count; i++)
            if (SPACE.ships_view[i].behind == (pass == 0)) KC_ShipDraw(i, i == SPACE.hovered_ship);
    }

    // The HUD: a title, the fleet, the commands
    KC_PixText("KAIROS COMMANDER  ::  ORBITAL", 8, 6, 0, KC_CRT_TEXT);
    int waiting = 0, working = 0;
    for (int i = 0; i < APP.session_count; i++) {
        waiting += KC_SessionWaitsForUser(&APP.sessions[i]);
        working += APP.sessions[i].state == EKC_Ship_Working;
    }
    KC_PixText(TextFormat("SHIPS %d   WORKING %d   WAITING FOR YOU %d", APP.session_count, working, waiting), 8, 6 + KC_PIX_LINE, 0, KC_CRT_DIM);
    if (APP.session_count == 0)
        KC_PixCentered("NO SHIPS IN ORBIT: LAUNCH ONE WITH NEW SHIP", (Rectangle){ 0, center.y + KC_SpaceEarthDiameter() / 2.0f + 18, (float)SPACE.width, 10 }, KC_CRT_TEXT);
    Rectangle new_ship = { (float)SPACE.width - KC_BUTTON_W - 8, 6, KC_BUTTON_W, KC_BUTTON_H };
    if (KC_PixButton(new_ship, 2, "NEW SHIP", false)) KC_SpaceOpenNewShip(NULL);
    Rectangle font = { new_ship.x - KC_BUTTON_W - 6, 6, KC_BUTTON_W, KC_BUTTON_H };
    if (KC_PixButton(font, 0, APP.settings.pixel_font ? "UNIFONT" : "PIXEL", false)) KC_SpaceToggleFont();
    if (APP.status[0] != '\0' && GetTime() - APP.status_time < 8)
        KC_PixText(APP.status, 8, SPACE.height - 14, SPACE.width - 16, APP.status_error ? KC_CRT_RED : KC_CRT_DIM);
    else
        KC_PixText("CLICK A SHIP: COCKPIT    N: NEW SHIP    1-9: SHIP N    F: FONT", 8, SPACE.height - 14, 0, KC_CRT_DIM);
    if (SPACE.hovered_ship >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) KC_SpaceEnterCockpit(SPACE.hovered_ship);

    // Keys, when no ImKairos control has the keyboard
    if (GUI_CTX.temp->control_focus_ptr == NULL) {
        if (IsKeyPressed(KEY_N)) KC_SpaceOpenNewShip(NULL);
        if (IsKeyPressed(KEY_F)) KC_SpaceToggleFont();
        for (int key = KEY_ONE; key <= KEY_NINE; key++)
            if (IsKeyPressed(key) && key - KEY_ONE < APP.session_count) KC_SpaceEnterCockpit(key - KEY_ONE);
        while (GetCharPressed() > 0) { }
    }
}
// < VIEWS

// > COCKPIT
static void KC_MonitorFrame(Rectangle screen, const char *title)
{
    DrawRectangleRec(screen, KC_CRT_BG);
    // Scanlines: every other row a little darker
    for (int y = (int)screen.y + 1; y < (int)(screen.y + screen.height); y += 2)
        DrawRectangle((int)screen.x, y, (int)screen.width, 1, (Color){ 0, 0, 0, 40 });
    if (title != NULL) {
        DrawRectangle((int)screen.x, (int)screen.y, (int)screen.width, 11, (Color){ 30, 56, 58, 255 });
        KC_PixText(title, screen.x + 3, screen.y + 1, screen.width - 6, KC_CRT_TEAL);
    }
}

static void KC_ProgressBar(Rectangle bar, int done, int total, bool unknown)
{
    DrawRectangleLinesEx(bar, 1, KC_CRT_DIM);
    Rectangle inner = { bar.x + 2, bar.y + 2, bar.width - 4, bar.height - 4 };
    if (unknown) {
        // Activity without a measure: a block that sweeps
        float t = (float)fmod(GetTime() * 0.7, 2.0);
        float x = inner.x + (t < 1 ? t : 2 - t) * (inner.width - 16);
        DrawRectangle((int)x, (int)inner.y, 16, (int)inner.height, KC_CRT_TEAL);
        return;
    }
    if (total <= 0) return;
    int cells = (int)(inner.width / 4), lit = cells * done / total;
    for (int i = 0; i < lit; i++) DrawRectangle((int)inner.x + i * 4, (int)inner.y, 3, (int)inner.height, KC_CRT_TEXT);
}

typedef struct {
    Rectangle   area;
    float       y;
    int         skip;       // Lines scrolled away
    Color       color;
    const char  *prefix;
} KC_WrapDraw;

static void KC_WrapLine(const char *text, int index, void *user)
{
    KC_WrapDraw *draw = user;
    (void)index;
    if (draw->skip > 0) { draw->skip--; return; }
    if (draw->y + 8 > draw->area.y + draw->area.height) return;
    float x = draw->area.x;
    if (draw->prefix != NULL) { KC_PixText(draw->prefix, x, draw->y, 0, KC_CRT_DIM); draw->prefix = NULL; }
    KC_PixText(text, x + 10, draw->y, draw->area.width - 10, draw->color);
    draw->y += KC_PIX_LINE;
}

// The last lines of a terminal with text, in `area`
static void KC_TermTail(KC_Terminal *term, Rectangle area, Color color)
{
    int rows = (int)(area.height / KC_PIX_LINE);
    if (rows < 1) return;
    char lines[64][160];
    int count = 0;
    for (int row = term->rows - 1; row >= -term->sb_count && row >= term->rows - 200 && count < rows && count < 64; row--) {
        char text[512];
        KC_TermText(term, row, 0, row, term->cols - 1, text, sizeof(text));
        char *end = text + strlen(text);
        while (end > text && (end[-1] == ' ' || end[-1] == '\n')) *--end = '\0';
        if (text[0] == '\0' && count == 0) continue;     // Empty rows under the last one
        snprintf(lines[count++], sizeof(lines[0]), "%s", text);
    }
    for (int i = 0; i < count; i++)
        KC_PixText(lines[i], area.x, area.y + (count - 1 - i) * KC_PIX_LINE, area.width, color);
}

// The main monitor: the ship, its tasks and progress, what it does, the
// conversation, the authorization and the instruction field
static void KC_MainMonitor(Rectangle screen, KC_Session *session)
{
    KC_MonitorFrame(screen, NULL);
    Rectangle area = { screen.x + 4, screen.y + 3, screen.width - 8, screen.height - 6 };
    float y = area.y;
    if (session == NULL) {
        KC_PixText("NO SHIP SELECTED", area.x, y, 0, KC_CRT_TEXT);
        return;
    }
    // Header: name, state, branch
    float width = KC_PixText(session->name, area.x, y, area.width * 0.5f, KC_CRT_WHITE);
    bool blink = session->state == EKC_Ship_Permission && fmod(GetTime(), 0.8) < 0.4;
    KC_PixText(KC_ShipStateName(session->state), area.x + width + 8, y, 0, blink ? KC_CRT_WHITE : KC_ShipStateColor(session->state));
    if (session->branch[0]) {
        float branch_w = fminf(KC_PixWidth(session->branch), area.width * 0.35f);
        KC_PixText(session->branch, area.x + area.width - branch_w, y, area.width * 0.35f, KC_CRT_DIM);
    }
    y += KC_PIX_LINE + 2;

    // Progress, from the task list only
    int done, total;
    KC_SessionProgress(session, &done, &total);
    bool active = session->state == EKC_Ship_Working || session->state == EKC_Ship_Launching;
    KC_ProgressBar((Rectangle){ area.x, y, area.width - 52, 8 }, done, total, total == 0 && active);
    KC_PixText(total > 0 ? TextFormat("%d/%d", done, total) : active ? "ACTIVE" : "--", area.x + area.width - 46, y, 0, KC_CRT_TEXT);
    y += 12;

    // Tasks: as many as fit in a third of the screen, the active one shown
    int max_tasks = (int)(screen.height * 0.32f / KC_PIX_LINE);
    int first = 0;
    for (int i = 0; i < session->task_count; i++)
        if (session->tasks[i].state == EKC_Task_Active && i >= max_tasks) first = i - max_tasks + 1;
    if (session->task_count == 0) {
        KC_PixText("NO TASK LIST REPORTED BY CLAUDE", area.x, y, area.width, KC_CRT_DIM);
        y += KC_PIX_LINE;
    }
    for (int i = first; i < session->task_count && i < first + max_tasks; i++) {
        const KC_Task *task = &session->tasks[i];
        const char *mark = task->state == EKC_Task_Done ? "[x]" : task->state == EKC_Task_Active ? "[>]" : "[ ]";
        Color color = task->state == EKC_Task_Done ? KC_CRT_DIM : task->state == EKC_Task_Active ? KC_CRT_WHITE : KC_CRT_TEXT;
        KC_PixText(mark, area.x, y, 0, color);
        KC_PixText(task->state == EKC_Task_Active && task->active[0] ? task->active : task->text, area.x + 20, y, area.width - 20, color);
        y += KC_PIX_LINE;
    }
    // Activity
    DrawRectangle((int)area.x, (int)y + 1, (int)area.width, 1, (Color){ 40, 70, 72, 255 });
    y += 4;
    const char *spinner = "|/-\\";
    char activity[200];
    snprintf(activity, sizeof(activity), "%c %s", active ? spinner[(int)(GetTime() * 8) % 4] : '*',
        session->activity[0] ? session->activity : "-");
    KC_PixText(activity, area.x, y, area.width, KC_CRT_TEAL);
    y += KC_PIX_LINE + 2;

    // The bottom: the authorization and the instruction field
    float bottom = area.y + area.height;
    float input_y = bottom - 10;
    float permission_y = input_y - 2 * KC_PIX_LINE - 4;
    bool permission = session->state == EKC_Ship_Permission;
    Rectangle conversation = { area.x, y, area.width, (permission ? permission_y : input_y - 4) - y };

    // Conversation: the last messages, newest at the bottom; the wheel scrolls back
    int lines = 0;
    for (int m = 0; m < session->message_count; m++) lines += KC_PixWrap(session->messages[m].text, area.width - 10, NULL, NULL) + 1;
    int visible = (int)(conversation.height / KC_PIX_LINE);
    if (KC_SpaceOver(conversation)) SPACE.conversation_scroll += GetMouseWheelMove() * 3;
    SPACE.conversation_scroll = Clamp(SPACE.conversation_scroll, 0, fmaxf(0, (float)(lines - visible)));
    KC_WrapDraw draw = { conversation, conversation.y, lines - visible - (int)SPACE.conversation_scroll, KC_CRT_TEXT, NULL };
    if (draw.skip < 0) draw.skip = 0;
    BeginScissorMode((int)conversation.x, (int)conversation.y, (int)conversation.width, (int)conversation.height);
    // In a render texture the scissor is in its own pixels: the canvas is the screen here
    for (int m = 0; m < session->message_count; m++) {
        const KC_Message *message = &session->messages[m];
        draw.color  = message->from_user ? KC_CRT_WHITE : KC_CRT_TEXT;
        draw.prefix = message->from_user ? ">" : "C";
        KC_PixWrap(message->text, area.width - 10, KC_WrapLine, &draw);
        if (draw.skip > 0) draw.skip--;
        else draw.y += KC_PIX_LINE / 2;
    }
    EndScissorMode();
    // Until Claude Code reports (a question before it starts, as trusting the
    // folder), its screen: Enter in the empty field answers
    if (session->state == EKC_Ship_Launching && session->term >= 0)
        KC_TermTail(&APP.terms[session->term], conversation, KC_CRT_DIM);
    else if (session->message_count == 0)
        KC_PixText("Type an instruction below and press Enter.", conversation.x, conversation.y, conversation.width, KC_CRT_DIM);

    if (permission) {
        Rectangle box = { area.x, permission_y, area.width, 2 * KC_PIX_LINE + 2 };
        DrawRectangleRec(box, (Color){ 60, 22, 16, 255 });
        DrawRectangleLinesEx(box, 1, KC_CRT_RED);
        KC_PixText("AUTHORIZATION REQUIRED", box.x + 3, box.y + 2, 0, KC_CRT_WHITE);
        KC_PixText(session->permission, box.x + 3, box.y + 2 + KC_PIX_LINE, box.width - 100, KC_CRT_TEXT);
        Rectangle allow = { box.x + box.width - 92, box.y + 3, 42, 16 };
        Rectangle deny  = { box.x + box.width - 46, box.y + 3, 42, 16 };
        bool over_allow = KC_SpaceOver(allow), over_deny = KC_SpaceOver(deny);
        DrawRectangleRec(allow, over_allow ? KC_CRT_GREEN : (Color){ 40, 80, 40, 255 });
        DrawRectangleRec(deny, over_deny ? KC_CRT_RED : (Color){ 90, 30, 24, 255 });
        KC_PixCentered("ALLOW", allow, over_allow ? BLACK : KC_CRT_WHITE);
        KC_PixCentered("DENY", deny, over_deny ? BLACK : KC_CRT_WHITE);
        if (KC_SpaceClicked(allow)) KC_AppAnswerPermission(true);
        if (KC_SpaceClicked(deny))  KC_AppAnswerPermission(false);
    }

    // The instruction field: typed when no ImKairos control has the keyboard
    bool typing = GUI_CTX.temp->control_focus_ptr == NULL;
    DrawRectangle((int)area.x - 2, (int)input_y - 2, (int)area.width + 4, 12, (Color){ 22, 40, 42, 255 });
    char shown[1100];
    snprintf(shown, sizeof(shown), "> %s", SPACE.input);
    // The end of a long instruction: what is being typed
    char ascii[1200];
    KC_PixAscii(shown, ascii, sizeof(ascii));
    const char *tail = ascii;
    while (KC_PixWidth(tail) > area.width - 8 && tail[1] != '\0') tail++;
    float text_w = KC_PixText(tail, area.x, input_y, area.width, typing ? KC_CRT_WHITE : KC_CRT_DIM);
    if (typing && fmod(GetTime(), 1.0) < 0.6) DrawRectangle((int)(area.x + text_w + 1), (int)input_y, 5, 8, KC_CRT_TEXT);
    if (SPACE.input[0] == '\0')
        KC_PixText(session->term >= 0 ? "instruction for Claude, Enter sends" : "Claude Code is not running", area.x + 16, input_y, area.width - 16, KC_CRT_DIM);
}

static void KC_WorktreeMonitor(Rectangle screen, KC_Session *session)
{
    KC_MonitorFrame(screen, "WORKTREE");
    if (session == NULL) return;
    float x = screen.x + 4, y = screen.y + 14, width = screen.width - 8;
    KC_PixText(session->worktree ? session->branch : "no git worktree", x, y, width, KC_CRT_WHITE);
    y += KC_PIX_LINE;
    if (!session->git_ok) {
        KC_PixText(session->worktree ? "reading git..." : "project directory", x, y, width, KC_CRT_DIM);
        return;
    }
    KC_PixText(TextFormat("FILES %d", session->files), x, y, 0, KC_CRT_TEXT);
    float w = KC_PixText(TextFormat("+%d", session->added), x + width * 0.45f, y, 0, KC_CRT_GREEN);
    KC_PixText(TextFormat("-%d", session->deleted), x + width * 0.45f + w + 6, y, 0, KC_CRT_RED);
    y += KC_PIX_LINE;
    if (session->untracked > 0) {
        KC_PixText(TextFormat("NEW %d (untracked)", session->untracked), x, y, width, KC_CRT_DIM);
        y += KC_PIX_LINE;
    }
    for (int i = 0; i < session->changed_count && y + 8 < screen.y + screen.height; i++) {
        KC_PixText(session->changed[i], x, y, width, session->changed[i][0] == '?' ? KC_CRT_DIM : KC_CRT_TEXT);
        y += KC_PIX_LINE;
    }
    if (session->files == 0) KC_PixText("clean", x, y, width, KC_CRT_DIM);
}

static const char *KC_CommandState(EKC_Cmd command, Color *color)
{
    int slot = KC_AppCommandSlot(command);
    *color = KC_CRT_DIM;
    if (slot < 0) return "--";
    KC_Terminal *term = &APP.terms[slot];
    if (term->running) {
        *color = KC_CRT_TEAL;
        return TextFormat("RUNNING %.0fs", GetTime() - APP.term_started[slot]);
    }
    *color = term->exit_status == 0 ? KC_CRT_GREEN : KC_CRT_RED;
    return term->exit_status == 0 ? "OK" : TextFormat("FAILED %d", term->exit_status);
}

static void KC_SystemsMonitor(Rectangle screen, KC_Session *session, bool with_output)
{
    KC_MonitorFrame(screen, "SYSTEMS");
    if (session == NULL) return;
    float x = screen.x + 4, y = screen.y + 14, width = screen.width - 8;
    static const EKC_Cmd commands[] = { EKC_Cmd_Build, EKC_Cmd_Test, EKC_Cmd_Run };
    for (int i = 0; i < 3; i++) {
        Color color;
        const char *state = KC_CommandState(commands[i], &color);
        KC_PixText(TextFormat("%-5s", KC_CommandName(commands[i])), x, y, 0, KC_CRT_TEXT);
        KC_PixText(state, x + 36, y, width - 36, color);
        y += KC_PIX_LINE;
    }
    // The processes of this ship
    DrawRectangle((int)x, (int)y + 1, (int)width, 1, (Color){ 40, 70, 72, 255 });
    y += 4;
    int running = 0;
    for (int i = 0; i < APP.term_count; i++) running += APP.terms[APP.term_order[i]].running;
    KC_PixText(TextFormat("PROCESSES %d", running), x, y, 0, KC_CRT_TEXT);
    y += KC_PIX_LINE;
    for (int i = 0; i < APP.term_count && y + 8 < screen.y + screen.height - (with_output ? 34 : 0); i++) {
        KC_Terminal *term = &APP.terms[APP.term_order[i]];
        if (!term->running) continue;
        KC_PixText(TextFormat("%d %s", (int)term->pid, term->title), x, y, width, KC_CRT_TEAL);
        y += KC_PIX_LINE;
    }
    if (with_output) {
        // The run's last lines
        int slot = KC_AppCommandSlot(EKC_Cmd_Run);
        float bottom = screen.y + screen.height - 3;
        if (slot >= 0 && bottom - y > KC_PIX_LINE)
            KC_TermTail(&APP.terms[slot], (Rectangle){ x, y + 2, width, bottom - y - 2 }, KC_CRT_DIM);
    }
}

// The run's output, on a screen of its own
static void KC_OutputMonitor(Rectangle screen)
{
    KC_MonitorFrame(screen, "RUN OUTPUT");
    int slot = KC_AppCommandSlot(EKC_Cmd_Run);
    float x = screen.x + 4, top = screen.y + 14, width = screen.width - 8;
    if (slot < 0) {
        KC_PixText("RUN starts the project here", x, top, width, KC_CRT_DIM);
        return;
    }
    KC_Terminal *term = &APP.terms[slot];
    KC_TermTail(term, (Rectangle){ x, top, width, screen.y + screen.height - 3 - top }, term->running ? KC_CRT_TEXT : KC_CRT_DIM);
}

static void KC_CockpitLights(KC_Session *session)
{
    if (!IsTextureValid(SPACE.lights) || session == NULL) return;
    bool blink = fmod(GetTime(), 0.8) < 0.4;
    Color build_color, test_color;
    KC_CommandState(EKC_Cmd_Build, &build_color);
    KC_CommandState(EKC_Cmd_Test, &test_color);
    int run_slot = KC_AppCommandSlot(EKC_Cmd_Run);
    // Lamp: 0 off, 1 green, 2 amber, 3 red, 4 blue
    int lamps[KC_MAX_LIGHTS] = {
        session->term >= 0 && APP.terms[session->term].running ? 1 : 0,                  // Claude Code
        session->state == EKC_Ship_Working ? 4 : 0,                                         // Working
        (session->state == EKC_Ship_Waiting || session->state == EKC_Ship_Ready) && blink ? 2 : 0,
        session->state == EKC_Ship_Permission && blink ? 3 : 0,                             // Authorization
        build_color.r == KC_CRT_GREEN.r ? 1 : build_color.r == KC_CRT_RED.r ? 3 : build_color.r == KC_CRT_TEAL.r ? 4 : 0,
        test_color.r == KC_CRT_GREEN.r ? 1 : test_color.r == KC_CRT_RED.r ? 3 : test_color.r == KC_CRT_TEAL.r ? 4 : 0,
        run_slot >= 0 && APP.terms[run_slot].running ? 4 : 0,
        session->files > 0 ? 2 : 0,                                                         // Uncommitted changes
    };
    for (int i = 0; i < SPACE.light_count; i++) {
        Rectangle at = KC_CockpitRect((Rectangle){ SPACE.light_at[i].x, SPACE.light_at[i].y, KC_LIGHT_CELL, KC_LIGHT_CELL });
        Rectangle cell = { (float)lamps[i % 8] * KC_LIGHT_CELL, 0, KC_LIGHT_CELL, KC_LIGHT_CELL };
        DrawTextureRec(SPACE.lights, cell, (Vector2){ at.x, at.y }, WHITE);
    }
}

static void KC_CockpitKeys(void)
{
    if (GUI_CTX.temp->control_focus_ptr != NULL) return;
    int codepoint;
    while ((codepoint = GetCharPressed()) > 0) {
        size_t length = strlen(SPACE.input);
        int bytes = 0;
        const char *utf8 = CodepointToUTF8(codepoint, &bytes);
        if (length + (size_t)bytes + 1 < sizeof(SPACE.input)) {
            memcpy(SPACE.input + length, utf8, (size_t)bytes);
            SPACE.input[length + (size_t)bytes] = '\0';
        }
    }
    if (KC_KeyRepeat(KEY_BACKSPACE)) {
        size_t length = strlen(SPACE.input);
        while (length > 0 && (SPACE.input[length - 1] & 0xC0) == 0x80) length--;   // A whole character
        if (length > 0) length--;
        SPACE.input[length] = '\0';
    }
    if (KC_CtrlDown() && IsKeyPressed(KEY_V)) {
        const char *clipboard = GetClipboardText();
        if (clipboard != NULL) strncat(SPACE.input, clipboard, sizeof(SPACE.input) - strlen(SPACE.input) - 1);
    }
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && SPACE.input[0] != '\0') {
        KC_AppSendToClaude(SPACE.input);
        SPACE.input[0] = '\0';
        SPACE.conversation_scroll = 0;
    } else if (KC_AppSession() != NULL && KC_AppSession()->state == EKC_Ship_Launching && KC_AppSession()->term >= 0) {
        // A question on Claude Code's screen before it starts: arrows and Enter answer it
        KC_Terminal *term = &APP.terms[KC_AppSession()->term];
        if (IsKeyPressed(KEY_ENTER))    KC_TermKey(term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
        if (KC_KeyRepeat(KEY_UP))       KC_TermKey(term, VTERM_KEY_UP, VTERM_MOD_NONE);
        if (KC_KeyRepeat(KEY_DOWN))     KC_TermKey(term, VTERM_KEY_DOWN, VTERM_MOD_NONE);
    }
    if (IsKeyPressed(KEY_ESCAPE)) KC_SpaceEnterOrbital();
}

static void KC_CockpitView(float dt)
{
    KC_Session *session = KC_AppSession();
    KC_ShipsUpdate(dt);
    KC_SpaceBackground();
    Vector2 origin = KC_CockpitOrigin();

    // The Earth through the windshield, where this ship is: nearer, bigger
    if (session != NULL) {
        KC_ShipView *ship = &SPACE.ships_view[APP.session];
        Rectangle glass = KC_CockpitRect(SPACE.windshield);
        int diameter = ship->radius > 0.75f ? 48 : ship->radius > 0.45f ? 96 : ship->radius > 0.15f ? 192 : 320;
        float sway = sinf(ship->angle) * glass.width * 0.22f;
        Vector2 center = { glass.x + glass.width / 2 + sway, glass.y + glass.height * 0.55f + diameter * 0.25f };
        KC_SpaceEarth(center, diameter);
    }

    // The cockpit, its sides beyond the art in its hull color
    if (origin.x > 0) {
        DrawRectangle(0, 0, (int)origin.x, SPACE.height, KC_HULL_COLOR);
        DrawRectangle((int)origin.x + KC_SPACE_W, 0, SPACE.width - (int)origin.x - KC_SPACE_W, SPACE.height, KC_HULL_COLOR);
    }
    if (IsTextureValid(SPACE.cockpit)) DrawTexture(SPACE.cockpit, (int)origin.x, (int)origin.y, WHITE);

    KC_MainMonitor(KC_CockpitRect(SPACE.main_screen), session);
    Rectangle screens[3];
    for (int i = 0; i < SPACE.screen_count; i++) screens[i] = KC_CockpitRect(SPACE.screens[i]);
    if (SPACE.screen_count > 0) KC_WorktreeMonitor(screens[0], session);
    if (SPACE.screen_count > 1) KC_SystemsMonitor(screens[1], session, SPACE.screen_count < 3);
    if (SPACE.screen_count > 2) KC_OutputMonitor(screens[2]);
    if (IsTextureValid(SPACE.monitor_main))
        DrawTextureV(SPACE.monitor_main, Vector2Add(origin, SPACE.monitor_main_at), WHITE);
    for (int i = 0; i < SPACE.screen_count && IsTextureValid(SPACE.monitor_small); i++)
        if (SPACE.monitor_small_at[i].x > 0 || SPACE.monitor_small_at[i].y > 0)
            DrawTextureV(SPACE.monitor_small, Vector2Add(origin, SPACE.monitor_small_at[i]), WHITE);
    KC_CockpitLights(session);

    for (int i = 0; i < EKC_Button_Count; i++) {
        Rectangle rect = KC_CockpitRect((Rectangle){ SPACE.button_at[i].x, SPACE.button_at[i].y, KC_BUTTON_W, KC_BUTTON_H });
        bool lit = false;
        if (i == EKC_Button_Run || i == EKC_Button_Build || i == EKC_Button_Test) {
            static const EKC_Cmd commands[] = { EKC_Cmd_Build, EKC_Cmd_Run, EKC_Cmd_Test };
            int slot = KC_AppCommandSlot(commands[i]);
            lit = slot >= 0 && APP.terms[slot].running;
        }
        if (KC_PixButton(rect, KC_BUTTON_COLORWAY[i], KC_BUTTON_LABELS[i], lit)) KC_SpaceButton(i);
    }
    // The last status line, over the windshield's lower edge
    if (APP.status[0] != '\0' && GetTime() - APP.status_time < 6) {
        Rectangle glass = KC_CockpitRect(SPACE.windshield);
        float y = fmaxf(2, glass.y + 4);
        float w = fminf(KC_PixWidth(APP.status) + 8, glass.width - 16);
        DrawRectangle((int)(glass.x + (glass.width - w) / 2), (int)y - 2, (int)w, 12, (Color){ 0, 0, 0, 170 });
        KC_PixText(APP.status, glass.x + (glass.width - w) / 2 + 4, y, w - 8, APP.status_error ? KC_CRT_RED : KC_CRT_TEXT);
    }
    KC_CockpitKeys();
}
// < COCKPIT

void KC_SpaceDraw(void)
{
    double now = GetTime();
    float dt = SPACE.last_time > 0 ? (float)fmin(0.1, now - SPACE.last_time) : 0;
    SPACE.last_time = now;
    BeginTextureMode(SPACE.canvas);
        if (SPACE.view == EKC_View_Cockpit && KC_AppSession() == NULL) SPACE.view = EKC_View_Orbital;
        if (SPACE.view == EKC_View_Cockpit) KC_CockpitView(dt);
        else KC_OrbitalView(dt);
    EndTextureMode();
}
#endif
// < MODULE: UI SPACE
