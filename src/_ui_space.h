#pragma once
// > MODULE: UI SPACE
// Kairos Commander drawn as a 1993 PC space simulator: ImKairos windows
// over its land wallpaper, on the desk's columns (_ui_desk.h): two
// cockpits, the orbit over the project.
//
//   Orbit     a window with two tabs. Active: pixel art over space, a panel
//             per ship in the manner of Norton's disk tools: the ship, its
//             name, the map of its tasks in blocks (done, in progress, failed,
//             pending; its Claude Code reports them, never a made-up
//             percentage) and its gas, what is left of its context window. The
//             plan's limits are always at the top. A ship that waits for the
//             user bobs. A commander goes first, twice as big and outlined in
//             gold. A click on a panel opens the ship's cockpit. Hangar: every
//             ship in a row, and the plan in detail.
//   Cockpit   an ImKairos window per ship: the cockpit art (its windshield
//             showing the Earth where the ship is) scaled to the window, and
//             over its monitors ImKairos controls laid out with the grid: the
//             tasks, the progress, the images, the worktree, the build, test,
//             run and processes, and Claude Code's own screen (the terminal it
//             runs in: its colors, its markdown, its dialogs). Without room
//             for it, over the art or without Claude Code running, the
//             conversation as the hooks tell it, with an instruction field
//             and the authorizations; a button changes it. Eight buttons act on the ship's worktree. Two
//             docked in the desk's columns (more floating), or one maximized
//             for the full view. DIFF and TERMINAL open the IDE windows
//             on the ship's worktree; Escape or BACK put the cockpit away.
//
// The art is in assets/space (docs/art.md, run/build-art.sh); its layout in
// assets/space/cockpit.ini. Sessions are KC_Session (_session.h): this module
// only draws them and keeps where each ship is drawn (KC_ShipView).
#include "_ui_diff.h"
#include "_keyboard.h"
#include "_voice.h"

#define KC_LOOK_WINDOWS     EGUI_ThemeColor_Gray
#define KC_LOOK_NAV         EGUI_ThemeColor_Gray
#define KC_LOOK_EDITOR      EGUI_ThemeColor_Abstractica  // Editor, terminal, diff, image

#define KC_SPACE_W          640     // Logical resolution of the art
#define KC_SPACE_H          480
#define KC_SPACE_DIR        "assets/space"
#define KC_MUSIC_HALF_S     0.25    // Seconds of music decoded ahead, twice: frames this slow do not stop it
#define KC_MUSIC_DIR        "assets/music"
#define KC_MUSIC_DEFAULT    BROKY_AI_ROOT "/mus/DriftOverD.mp3"
#define KC_SHIP_CELL        48
#define KC_BUTTON_W         64
#define KC_BUTTON_H         28
#define KC_SOCKETS          8       // For buttons in the cockpit's art
#define KC_LIGHT_CELL       12
#define KC_MAX_LIGHTS       16
#define KC_SCREEN_MIN_COLS  48              // Claude Code's screen by itself from this width

// The monitors' colors: a CRT in amber and petrol over the art, the IDE's
// own (KairosEditor's) in a compact cockpit
typedef struct {
    Color           bg, text, dim, teal, green, red, white, title;
} KC_ScreenColors;

static const KC_ScreenColors KC_CRT_COLORS = {
    {  10,  20,  22, 255 }, { 232, 168,  80, 255 }, { 138, 104,  62, 255 }, {  86, 178, 176, 255 },
    { 132, 204, 110, 255 }, { 226,  84,  60, 255 }, { 236, 226, 206, 255 }, {  30,  56,  58, 255 },
};
static const KC_ScreenColors KC_IDE_COLORS = {
    {  22,  22,  24, 255 }, { 212, 212, 212, 255 }, { 110, 112, 118, 255 }, { 222, 132,  82, 255 },
    { 120, 200, 110, 255 }, { 230, 100,  90, 255 }, { 240, 240, 240, 255 }, {  42,  42,  46, 255 },
};
static KC_ScreenColors KC_SCREEN = { 0 };

#define KC_CRT_BG           (KC_SCREEN.bg)
#define KC_CRT_TEXT         (KC_SCREEN.text)
#define KC_CRT_DIM          (KC_SCREEN.dim)
#define KC_CRT_TEAL         (KC_SCREEN.teal)
#define KC_CRT_GREEN        (KC_SCREEN.green)
#define KC_CRT_RED          (KC_SCREEN.red)
#define KC_CRT_WHITE        (KC_SCREEN.white)
#define KC_GOLD             (Color){ 255, 204,  72, 255 }       // A commander's
#define KC_HULL_COLOR       (Color){  24,  26,  28, 255 }

// The hangar's text on the light windows (KC_LOOK_WINDOWS), dark enough to
// be read (4.5:1, TestContrast): its headings, its days, and a color of each
// state, all different
#define KC_HANGAR_HEAD      (Color){   0,  48,  66, 255 }       // SHIP STATE DONE GAS
#define KC_HANGAR_DAY       (Color){  60,  40,   0, 255 }       // TODAY YESTERDAY OLDER
static const Color KC_HANGAR_STATES[EKC_Ship_Count] = {
    {  40,  46,  46, 255 },     // DORMANT
    {  86,  24,   0, 255 },     // LAUNCHING
    {   0,  54,  10, 255 },     // READY
    {   8,  28, 136, 255 },     // WORKING
    {  92,   0,  64, 255 },     // AUTHORIZE
    {  60,  10, 110, 255 },     // WAITING
    {  96,   0,   0, 255 },     // FAILED
};

#define KC_SHIP_WIN_ID(i)   (20 + (i))      // ImKairos window of ship i's cockpit
#define KC_SHIP_OF_WIN(id)  ((id) - 20)

typedef enum {
    EKC_Button_Build,
    EKC_Button_Run,
    EKC_Button_Test,
    EKC_Button_Stop,
    EKC_Button_Code,
    EKC_Button_Diff,
    EKC_Button_Terminal,
    EKC_Button_Hangar,      // To the hangar; launched again when it is there
    EKC_Button_Restart,     // Instead of Run on a ship of Kairos Commander itself: Build and restart
    EKC_Button_Integrate,   // On or off: its finished work to the development branch, or kept on its own
    EKC_Button_Rename,
    EKC_Button_Status,      // A commander's: a report of the fleet
    EKC_Button_Clean,       // A commander's: the ships that are done to the hangar
    EKC_Button_Count
} EKC_Button;

// A ship's cockpit window: its scene (the art, 640x480) and its controls
typedef struct {
    RenderTexture2D scene;
    char            input[2048];        // The instruction field
    float           scroll;             // Conversation lines scrolled back
    Rectangle       buttons[EKC_Button_Count];         // Where its buttons were drawn
    Rectangle       input_rect;         // Where its instruction field was drawn
    bool            art;                // Drawn with its art, or compact
    bool            show_art;           // Its view: the art, or compact (settings' cockpit_art at first)
    bool            mode_set;
    int             screen;             // 0 auto, 1 the conversation, 2 Claude Code's screen
    bool            embedded;           // Claude Code's screen was drawn in it
    bool            screen_focus;       // Give it the keyboard
    bool            talk;               // The keyboard to Claude Code's screen, or to the field without it
    Rectangle       screen_rect;        // Where it was drawn
    uint64_t        tasks_open;         // Its tasks whose subtasks show, a bit each
    int             tasks_total;        // Of the list they were opened in
    int             tasks_first;        // The first row in sight, when the wheel moved them
    bool            tasks_moved;
    Rectangle       tasks_rect;         // Where its tasks were drawn
    Rectangle       progress_rect;      // Its progress monitor, as drawn last
    int             progress_done, progress_total;  // What it showed
    float           progress_scale;     // How big its percentage was, in times the text
    Rectangle       screen_button;      // Where the button that changes it was drawn
    Rectangle       talk_rect;          // Where its Talk was drawn
    Rectangle       send_rect;          // And its Send, beside it
} KC_Cockpit;

// Where a ship is drawn, and the Earth its cockpit sees
typedef struct {
    float           angle;          // Around the Earth, radians
    float           radius;         // 0 low orbit (its context window full) .. 1 far
    float           hold;           // Phase of its bob
    Vector2         position;       // Its center, in logical pixels
} KC_ShipView;

typedef struct {
    bool            loaded;
    Texture2D       ships_shape;    // ships.png in white: a commander's outline
    Texture2D       space, earth, ships, thrust, cockpit, monitor_main, monitor_small, buttons, lights;
    Rectangle       earth_cells[4];
    int             earth_diameter[4];
    int             earth_count;
    // Layout of cockpit.png
    Rectangle       windshield, main_screen, screens[3];
    int             screen_count;
    Vector2         button_at[KC_SOCKETS];
    Vector2         light_at[KC_MAX_LIGHTS];
    int             light_count;
    Vector2         monitor_main_at, monitor_small_at[3];
    // The orbit window's canvas (KC_ORBIT_ID)
    RenderTexture2D orbit;
    int             orbit_scale;
    Rectangle       orbit_rect;     // Where its canvas was drawn, on the screen
    int             open_request;   // A ship clicked: its cockpit opens next frame
    int             front_cockpit;  // The cockpit window last seen in front, 0 none
    int             orbit_tab;      // 0 the panels of the active ships, 1 the hangar (a list), 2 what each has used (a list), 3 the backlog
    float           orbit_scroll;   // Panels scrolled away above, in logical pixels
    int             lane_of[KC_MAX_SESSIONS];   // Lane of each ship in the orbit, -1 not there
    int             lane_count;
    int             lane_at[KC_MAX_SESSIONS];   // Where the lane of each ship starts, in lanes: a commander's is two while they fit
    int             lane_units;
    Rectangle       hangar_rect;    // The hangar's list, under the buttons
    // The Tasks tab: the backlog of a project
    char            backlog_repo[KC_PATH_MAX];      // Its project; empty, the selected ship's or the last
    char            backlog_input[KC_BACKLOG_TEXT];
    Rectangle       backlog_input_rect, backlog_add_rect, backlog_talk_rect, backlog_auto_rect, backlog_project_rect;
    Rectangle       backlog_launch_rect[KC_BACKLOG_TASKS], backlog_edit_rect[KC_BACKLOG_TASKS], backlog_up_rect[KC_BACKLOG_TASKS];
    float           hangar_scroll, hangar_height;   // Its scroll, and all its rows' height
    Rectangle       open_rect[KC_MAX_SESSIONS];     // Open of each ship in the hangar's list, or in the Tasks tab's last built
    bool            talk_request;               // A commander's button: next frame, as open_request
    const char      *talk_text;                 // What it asks, NULL to talk
    Rectangle       commander_rect;             // Where it was drawn (none on the Tasks tab)
    // Logical size of the canvas being drawn (the orbit)
    int             width, height;
    Vector2         mouse;          // In the orbit's logical pixels
    bool            mouse_free;     // Over the orbit, not under another window
    // Ships
    KC_ShipView     ships_view[KC_MAX_SESSIONS];
    KC_Cockpit      cockpits[KC_MAX_SESSIONS];
    int             hovered_ship;
    double          last_time;
    // Background music
    bool            audio;
    Music           music;
    bool            playing;
    // The image window: one of a ship's images, the others a click away
    char            image_paths[16][KC_PATH_MAX];
    int             image_count, image_index;
    Texture2D       image;
    char            image_loaded[KC_PATH_MAX];
    long            image_mtime;
    double          image_checked;
    // New ship window
    char            new_repo[KC_PATH_MAX];
    char            new_name[48];
    char            new_prompt[2048];
    bool            new_opened;     // Just now: the Enter that chose its project is not for it
    // Rename window
    char            rename_id[40];  // Whose: its session
    char            rename_text[48];
    bool            rename_opened;  // Just now: its text selected
    Rectangle       rename_ok;      // Where its button was drawn
    // Dictation, one at a time: into New ship's prompt or a cockpit
    KC_Voice        voice;
    int             voice_ship;     // Whose cockpit, KC_TALK_NEW_SHIP or KC_TALK_BACKLOG
    double          voice_failed;   // When it last gave nothing: its Talk says so a while
    bool            voice_screen;   // For Claude Code's own prompt, through voice_text
    char            voice_text[2048];   // What was said: then into its field
    char            *voice_field;   // The field it is for, and its size
    size_t          voice_field_size;
    bool            voice_choose;   // The field had text: added to it, or instead of it? (a modal)
    Rectangle       choose_add_rect, choose_new_rect;   // Where its buttons were drawn
    Rectangle       talk_rect;      // Where its Talk button was drawn
} KC_Space;

static KC_Space SPACE;

#define KC_TALK_NEW_SHIP    (-1)
#define KC_TALK_BACKLOG     (-2)        // The Tasks tab's field
#define KC_VOICE_DEAF       20      // Tenths of a second without sound: Talk says so

// > INDEX
void    KC_DeskOpenWindow(EKC_Win win);         // _ui_desk.h
void    KC_DeskOpenLauncher(bool show);
void    KC_SpaceLoad(void);
void    KC_SpaceUnload(void);
void    KC_SpaceDraw(void);                     // The orbital canvas and the open cockpits' scenes
void    KC_SpaceDrawCursor(void);
void    KC_SpaceOpenCockpit(int session);       // Its window, in front; it becomes the selected ship
void    KC_SpaceCloseCockpit(int session);      // Minimized: the session goes on
bool    KC_SpaceCockpitShown(int session);
void    KC_SpaceSetScreen(int session, int screen);     // KC_Cockpit.screen; Claude Code's takes the keyboard
int     KC_SpaceCockpitOfTerm(int slot);
void    KC_SpaceOpenNewShip(const char *repo);
// The commander's cockpit with the keyboard, launched if there is none; an
// instruction for it, or NULL
void    KC_SpaceTalkCommander(const char *instruction);
// To the selected ship's Claude Code; a commander whose context has grown is
// relieved with it, and the new one's cockpit opens in the next frame
bool    KC_SpaceSend(const char *text);
void    KC_SpaceOpenOrbit(void);                // Its window, docked in its slot
void    KC_OrbitContents(GUI_Window *window);
bool    KC_SpaceSetHangar(int session, bool hangar);    // Out of the orbit, or back; false: no room there
void    KC_SpaceButton(int session, EKC_Button button);     // What a cockpit button does
Rectangle KC_SpaceShipRect(int session);        // Where a ship is, on the screen
Rectangle KC_SpaceButtonRect(int session, EKC_Button button);
void    KC_NewShipContents(GUI_Window *window);
void    KC_SpaceOpenRename(int session);
void    KC_RenameContents(GUI_Window *window);
// Dictate into a ship's cockpit (its field, or Claude Code's prompt when its
// screen shows), KC_TALK_NEW_SHIP's prompt or KC_TALK_BACKLOG's field; again, enough. Never sends it.
void    KC_SpaceTalk(int session);
void    KC_SpaceVoicePoll(void);
bool    KC_SpaceVoiceDeaf(void);   // Nothing heard yet, for a while
// What was said, into a field that had text: after it, or only the new. A
// modal over everything, after the windows, every frame
void    KC_SpaceTalkChoice(void);
void    KC_SpaceTalkChoose(bool add);
const char *KC_BacklogRepo(void);              // The Tasks tab's project
void    KC_SpaceOpenImage(int session, int index);  // Its index-th image (KC_SessionImages)
void    KC_ImageContents(GUI_Window *window);
void    KC_CockpitContents(GUI_Window *window);
// Background music, repeating: settings.ini's [sound] music, or the first
// file of assets/music; M or the MUSIC button silence it and back
void    KC_MusicStart(void);
void    KC_MusicUpdate(void);
void    KC_MusicStop(void);
void    KC_MusicToggle(void);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_BUTTON_LABELS[EKC_Button_Count] = { "BUILD", "RUN", "TEST", "STOP", "CODE", "DIFF", "TERMINAL", "HANGAR", "RESTART", "INTEGRATE", "RENAME", "STATUS", "CLEAN UP" };
// The buttons a cockpit shows, in two groups: what it runs, [Integrate]
// [Run] [Stop], and the rest, [Terminal] [Diff] [Rename] [Hangar] (BUILD and
// TEST stay for F7, F6 and scripts, CODE for scripts: a file of the Project
// window opens the editor). On Kairos Commander itself Run is Build and
// restart, without Stop: the IDE is what would run. HANGAR sends the ship to
// the hangar and puts its cockpit away, its session goes on; a ship in the
// hangar has LAUNCH there (Escape only puts it away). A commander neither
// runs the project nor changes code: it talks and gives orders, so what is
// asked of it most, in one click, [Status] [Clean up], and [Hangar]
static bool KC_CockpitItself(int index)
{
    return KC_AppIsItself(APP.sessions[index].dir);
}

// Those of a ship; how many, and where the second group starts
static int KC_CockpitButtons(int index, EKC_Button out[KC_SOCKETS], int *second)
{
    int count   = 0;
    bool itself = KC_CockpitItself(index);
    if (APP.sessions[index].commander) {
        *second = 0;
        out[count++] = EKC_Button_Status;
        out[count++] = EKC_Button_Clean;
        out[count++] = EKC_Button_Hangar;
        return count;
    }
    if (KC_SessionCanIntegrate(&APP.sessions[index])) out[count++] = EKC_Button_Integrate;
    out[count++] = itself ? EKC_Button_Restart : EKC_Button_Run;
    if (!itself) out[count++] = EKC_Button_Stop;
    *second = count;
    static const EKC_Button rest[] = { EKC_Button_Terminal, EKC_Button_Diff, EKC_Button_Rename, EKC_Button_Hangar };
    for (int k = 0; k < 4; k++) out[count++] = rest[k];
    return count;
}

// What the button says, when it is not its own label: NULL
static const char *KC_CockpitLabel(int index, EKC_Button button, bool caps)
{
    if (button == EKC_Button_Hangar && APP.sessions[index].hangar) return caps ? "LAUNCH" : "Launch";
    if (button == EKC_Button_Integrate)
        return APP.sessions[index].integrate ? caps ? "INTEGRATE ON" : "Integrate: On" : caps ? "INTEGRATE OFF" : "Integrate: Off";
    if (button == EKC_Button_Restart) return caps ? "BUILD AND RESTART" : "Build and restart";
    return NULL;
}

// Colorway of each button in buttons.png: gray, petrol, orange, red
// (Integrate's, gray when off)
static const int KC_BUTTON_COLORWAY[EKC_Button_Count] = { 1, 1, 1, 3, 0, 0, 0, 2, 2, 1, 0, 0, 0 };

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
        if (index >= 0 && index < KC_SOCKETS) SPACE.button_at[index] = at;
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
    for (int i = 0; i < KC_SOCKETS; i++) SPACE.button_at[i] = (Vector2){ 6.0f + i * 79, 448 };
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
    if (IsTextureValid(SPACE.ships)) {
        Image shape = LoadImage(KC_SPACE_DIR "/ships.png");
        ImageFormat(&shape, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        for (int i = 0; i < shape.width * shape.height; i++) {
            Color *pixel = &((Color *)shape.data)[i];
            *pixel = (Color){ 255, 255, 255, pixel->a };
        }
        SPACE.ships_shape = LoadTextureFromImage(shape);
        SetTextureFilter(SPACE.ships_shape, TEXTURE_FILTER_POINT);
        UnloadImage(shape);
    }
    SPACE.cockpit       = KC_SpaceTexture("cockpit.png");
    SPACE.monitor_main  = KC_SpaceTexture("monitor_main.png");
    SPACE.monitor_small = KC_SpaceTexture("monitor_small.png");
    SPACE.buttons       = KC_SpaceTexture("buttons.png");
    SPACE.lights        = KC_SpaceTexture("lights.png");
    SPACE.loaded        = IsTextureValid(SPACE.space) && IsTextureValid(SPACE.cockpit);
    SPACE.hovered_ship  = -1;
    SPACE.open_request  = -1;
    if (!SPACE.loaded) fprintf(stderr, "Kairos Commander: the art of %s is missing (run/build-art.sh)\n", KC_SPACE_DIR);
}

void KC_SpaceUnload(void)
{
    Texture2D *textures[] = { &SPACE.space, &SPACE.earth, &SPACE.ships, &SPACE.ships_shape, &SPACE.thrust, &SPACE.cockpit,
        &SPACE.monitor_main, &SPACE.monitor_small, &SPACE.buttons, &SPACE.lights };
    for (size_t i = 0; i < sizeof(textures) / sizeof(textures[0]); i++)
        if (IsTextureValid(*textures[i])) UnloadTexture(*textures[i]);
    if (IsRenderTextureValid(SPACE.orbit)) UnloadRenderTexture(SPACE.orbit);
    if (IsTextureValid(SPACE.image)) UnloadTexture(SPACE.image);
    for (int i = 0; i < KC_MAX_SESSIONS; i++)
        if (IsRenderTextureValid(SPACE.cockpits[i].scene)) UnloadRenderTexture(SPACE.cockpits[i].scene);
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
// The pointer is always ImKairos's own (art/broky/ico)
void KC_SpaceDrawCursor(void)
{
    GUI_DrawCursor();
}

// The window under the mouse is `id`: the first one, front to back, that
// holds it (as last drawn), and no overlay over it
static bool KC_SpaceTopWindowIs(int id)
{
    if (GUI_IsCursorOverOverlay()) return false;
    Vector2 mouse = GetMousePosition();
    for (int z = 0; z < GUI_CountWindows(); z++) {
        GUI_Window *window = GUI_GetWindowByZindex(z);
        if (window != NULL && !window->minimized && CheckCollisionPointRec(mouse, window->shape)) return window->id == id;
    }
    return false;
}

// A rectangle of the orbit's canvas, on the screen
static Rectangle KC_SpaceToScreen(Rectangle rect)
{
    float s = (float)SPACE.orbit_scale;
    return (Rectangle){ SPACE.orbit_rect.x + rect.x * s, SPACE.orbit_rect.y + rect.y * s, rect.width * s, rect.height * s };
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
    Rectangle art = { floorf((SPACE.width - KC_SPACE_W) / 2.0f), floorf((SPACE.height - KC_SPACE_H) / 2.0f), KC_SPACE_W, KC_SPACE_H };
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

// > TASK BLOCKS
// A task list as a map of blocks, as a disk's: column by column, each task
// its share of them. What is done is solid, what is in progress is read by a
// moving head, what failed is a bad block. Without a list, empty blocks
typedef enum {
    EKC_Block_Empty,        // Nothing reported
    EKC_Block_Pending,
    EKC_Block_Active,
    EKC_Block_Done,
    EKC_Block_Failed,
} EKC_Block;

static const Color KC_BLOCK_PANEL   = { 8, 22, 84, 235 };
static const Color KC_LANE_PANEL    = { 4, 6, 16, 110 };      // A ship's in the orbit: the galaxy shows through
static const Color KC_BLOCK_DONE    = { 84, 222, 226, 255 };
static const Color KC_BLOCK_ACTIVE  = { 244, 206, 76, 255 };
static const Color KC_BLOCK_FAILED  = { 226, 62, 48, 255 };
static const Color KC_BLOCK_PENDING = { 70, 96, 176, 255 };

static Color KC_TaskColor(EKC_Task state)
{
    return state == EKC_Task_Done ? KC_BLOCK_DONE : state == EKC_Task_Active ? KC_BLOCK_ACTIVE
         : state == EKC_Task_Failed ? KC_BLOCK_FAILED : KC_BLOCK_PENDING;
}

// `head`: the moving head is on it. `odd`: of every other task, to tell them apart
static void KC_BlockDraw(float x, float y, float size, EKC_Block block, bool head, bool odd)
{
    float unit = fmaxf(1, floorf(size / 6));
    Rectangle rect = { x, y, size, size };
    switch (block) {
    case EKC_Block_Empty:
        DrawRectangleRec((Rectangle){ x + floorf(size / 2) - unit / 2, y + floorf(size / 2) - unit / 2, unit, unit }, KC_BLOCK_PENDING);
        if (head) DrawRectangleRec(rect, KC_BLOCK_PENDING);
        break;
    case EKC_Block_Pending:
        DrawRectangleLinesEx(rect, unit, odd ? KC_BLOCK_PENDING : ColorBrightness(KC_BLOCK_PENDING, 0.25f));
        break;
    case EKC_Block_Active:
        DrawRectangleRec(rect, head ? WHITE : ColorBrightness(KC_BLOCK_ACTIVE, -0.55f));
        DrawRectangleRec((Rectangle){ x + unit, y + unit, size - 2 * unit, size - 2 * unit }, head ? KC_BLOCK_ACTIVE : ColorBrightness(KC_BLOCK_ACTIVE, -0.35f));
        break;
    case EKC_Block_Done:
    case EKC_Block_Failed: {
        Color color = block == EKC_Block_Failed ? KC_BLOCK_FAILED : odd ? ColorBrightness(KC_BLOCK_DONE, -0.22f) : KC_BLOCK_DONE;
        DrawRectangleRec(rect, ColorBrightness(color, -0.5f));
        DrawRectangleRec((Rectangle){ x, y, size - unit, size - unit }, color);
        if (block == EKC_Block_Failed) {
            for (float i = unit; i < size - unit; i += unit) {
                DrawRectangleRec((Rectangle){ x + i, y + i, unit, unit }, WHITE);
                DrawRectangleRec((Rectangle){ x + size - unit - i, y + i, unit, unit }, WHITE);
            }
        } else {
            DrawRectangleRec((Rectangle){ x, y, size - unit, unit }, ColorBrightness(color, 0.6f));
        }
        break;
    }
    }
}

static void KC_TaskBlocks(const KC_Session *session, Rectangle area, float size)
{
    float step = size + fmaxf(1, floorf(size / 6));
    int columns = (int)((area.width + step - size) / step), rows = (int)((area.height + step - size) / step);
    if (columns < 1 || rows < 1) return;
    int count = columns * rows, total, done;
    KC_SessionProgress(session, &done, &total);
    float y0 = floorf(area.y + (area.height - (rows * step - (step - size))) / 2);
    bool working = session->state == EKC_Ship_Working;
    int at = -1, first = 0, last = 0;           // The task being drawn (its n-th one) and its blocks
    for (int i = 0, n = 0; i < session->task_count || (total == 0 && i == 0); i++) {
        if (total > 0 && session->tasks[i].sub) continue;
        first   = total > 0 ? n * count / total : 0;
        last    = total > 0 ? (n + 1) * count / total : count;
        at      = i;
        n++;
        EKC_Task state  = total > 0 ? session->tasks[at].state : EKC_Task_Pending;
        int solid       = total > 0 ? first + (int)((last - first) * KC_TaskPart(session, at)) : first;
        int moving      = last > solid ? solid + (int)(GetTime() * 12) % (last - solid) : -1;
        for (int b = first; b < last; b++) {
            EKC_Block block = total == 0 ? EKC_Block_Empty : state == EKC_Task_Failed ? EKC_Block_Failed : b < solid ? EKC_Block_Done
                            : state == EKC_Task_Active ? EKC_Block_Active : EKC_Block_Pending;
            bool head = working && b == moving && (total == 0 || state == EKC_Task_Active);
            KC_BlockDraw(floorf(area.x) + (b / rows) * step, y0 + (b % rows) * step, size, block, head, n % 2 == 0);
        }
    }
}

// What is left of something, in segments: green, amber from a third, red from 15%
static void KC_LeftBar(Rectangle bar, float left, float unit)
{
    Color color = left <= 15 ? KC_BLOCK_FAILED : left <= 33 ? KC_BLOCK_ACTIVE : (Color){ 110, 206, 106, 255 };
    DrawRectangleRec(bar, (Color){ 4, 8, 30, 255 });
    DrawRectangleLinesEx(bar, unit, KC_BLOCK_PENDING);
    Rectangle inner = { bar.x + 2 * unit, bar.y + 2 * unit, bar.width - 4 * unit, bar.height - 4 * unit };
    float step = 4 * unit;
    int lit = (int)ceilf(inner.width / step * left / 100);
    for (int i = 0; i < lit; i++) {
        float x = inner.x + i * step;
        DrawRectangleRec((Rectangle){ x, inner.y, fminf(step - unit, inner.x + inner.width - x), inner.height }, color);
    }
}
// < TASK BLOCKS

// > PLAN
// What is left of the account's plan: the last one a ship's Claude Code told
static const KC_Session *KC_PlanSource(void)
{
    return KC_SessionPlan(APP.sessions, APP.session_count);
}

// Its window ended after it was told: what was used is of the last one
static bool KC_LimitOver(const KC_Limit *limit) { return limit->resets > 0 && (long)time(NULL) >= limit->resets; }

static float KC_LimitLeft(const KC_Limit *limit) { return KC_LimitOver(limit) ? 100 : 100 - limit->used; }

// "3h 05m", "2d 4h"
static const char *KC_TimeLeft(long seconds)
{
    long minutes = seconds > 0 ? (seconds + 59) / 60 : 0;
    if (minutes >= 24 * 60) return TextFormat("%ldd %ldh", minutes / (24 * 60), minutes / 60 % 24);
    return minutes >= 60 ? TextFormat("%ldh %02ldm", minutes / 60, minutes % 60) : TextFormat("%ldm", minutes);
}

// On the orbit's canvas: its name, a bar, "24% LEFT"
static void KC_PlanGauge(const char *name, const KC_Limit *limit, float x, float y, float width)
{
    float label = KC_PixWidth(name) + 5, words = KC_PixWidth("100% LEFT") + 4;
    KC_PixText(name, x, y, 0, KC_CRT_WHITE);
    float left = limit != NULL && limit->known ? KC_LimitLeft(limit) : 0;
    KC_LeftBar((Rectangle){ x + label, y, fmaxf(12, width - label - words), 9 }, left, 1);
    KC_PixText(limit != NULL && limit->known ? TextFormat("%d%% LEFT", (int)left) : "?", x + width - words + 4, y, 0,
        limit == NULL || !limit->known ? KC_CRT_DIM : left <= 15 ? KC_CRT_RED : KC_CRT_WHITE);
}
// < PLAN

// > LANES
// Each ship has a panel, in order, top to bottom, commanders first; more
// than fit, the wheel moves them
#define KC_LANE_LINES(n)    ((n) * KC_PIX_LINE + 6)

static Rectangle KC_LanesArea(void)
{
    float top = 4 + 2 * KC_PIX_LINE + 2;
    return (Rectangle){ 3, top, SPACE.width - 6.0f, fmaxf(1, SPACE.height - KC_PIX_LINE - 4 - top) };
}

static float KC_LaneHeight(void)
{
    int count = SPACE.lane_units > 0 ? SPACE.lane_units : 1;
    return floorf(Clamp(KC_LanesArea().height / count, (float)KC_LANE_LINES(2), (float)KC_LANE_LINES(4)));
}

// A commander's panel is two lanes while there is room for every ship
static int KC_LaneUnits(int index)
{
    if (!APP.sessions[index].commander) return 1;
    int units = 0;
    for (int i = 0; i < APP.session_count; i++)
        if (!APP.sessions[i].hangar) units += APP.sessions[i].commander ? 2 : 1;
    return units * KC_LANE_LINES(2) <= KC_LanesArea().height ? 2 : 1;
}

static int KC_ShipScale(int index) { return KC_LaneUnits(index); }

static Rectangle KC_LaneRect(int index)
{
    Rectangle area = KC_LanesArea();
    float height = KC_LaneHeight();
    return (Rectangle){ area.x, area.y + SPACE.lane_at[index] * height - SPACE.orbit_scroll, area.width, KC_LaneUnits(index) * height - 2 };
}

static void KC_LanesAssign(void)
{
    SPACE.lane_units = SPACE.lane_count = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < APP.session_count; i++) {
            if (APP.sessions[i].commander != (pass == 0)) continue;
            SPACE.lane_of[i] = -1;
            if (APP.sessions[i].hangar) continue;
            SPACE.lane_of[i] = SPACE.lane_count++;
            SPACE.lane_at[i] = SPACE.lane_units;
            SPACE.lane_units += KC_LaneUnits(i);
        }
    SPACE.orbit_scroll = Clamp(SPACE.orbit_scroll, 0, fmaxf(0, SPACE.lane_units * KC_LaneHeight() - KC_LanesArea().height));
}

static void KC_ShipsUpdate(float dt)
{
    if (SPACE.width > 0) KC_LanesAssign();
    for (int i = 0; i < APP.session_count; i++) {
        KC_Session *session = &APP.sessions[i];
        KC_ShipView *ship   = &SPACE.ships_view[i];
        ship->angle  = (float)(KC_Hash(session->id, strlen(session->id)) % 60) / 10.0f;   // Its view of the Earth
        ship->radius = 1 - (session->ctx_known ? session->ctx_percent / 100 : 0);
        // Waiting for the user: a slight bob
        ship->hold  += (KC_SessionWaitsForUser(session) ? 2.4f : 0) * APP.settings.ship_speed * dt;
        if (SPACE.width <= 0 || SPACE.lane_of[i] < 0) continue;
        Rectangle lane = KC_LaneRect(i);
        ship->position = (Vector2){ lane.x + 1 + KC_SHIP_CELL * KC_ShipScale(i) / 2.0f, floorf(lane.y + lane.height / 2) };
    }
}

Rectangle KC_SpaceShipRect(int index)
{
    Vector2 center = SPACE.ships_view[index].position;
    float size = (float)KC_SHIP_CELL * KC_ShipScale(index);
    Rectangle rect = { floorf(center.x - size / 2), floorf(center.y - size / 2), size, size };
    return KC_SpaceToScreen(rect);
}
// < LANES

static void KC_ShipSprite(int index)
{
    KC_Session *session = &APP.sessions[index];
    Vector2 center = SPACE.ships_view[index].position;
    if (KC_SessionWaitsForUser(session)) center.y += roundf(sinf(SPACE.ships_view[index].hold) * 2);
    int scale = KC_ShipScale(index), hull = session->hull % 3;
    float size = (float)KC_SHIP_CELL * scale;
    Rectangle place = { floorf(center.x - size / 2), floorf(center.y - size / 2), size, size };
    bool engines = session->state == EKC_Ship_Working || session->state == EKC_Ship_Launching || KC_SessionWaitsForUser(session);
    if (engines && IsTextureValid(SPACE.thrust)) {
        int frame = (int)(GetTime() * (session->state == EKC_Ship_Working ? 8 : 4) + index) % 4;
        Rectangle cell = { 0, (float)(hull * 4 + frame) * KC_SHIP_CELL, KC_SHIP_CELL, KC_SHIP_CELL };
        DrawTexturePro(SPACE.thrust, cell, place, (Vector2){ 0, 0 }, 0, WHITE);
    }
    if (!IsTextureValid(SPACE.ships)) {
        DrawRectangle((int)center.x - 4, (int)center.y - 2, 8, 4, KC_CRT_WHITE);
        return;
    }
    Rectangle cell = { 0, (float)hull * KC_SHIP_CELL, KC_SHIP_CELL, KC_SHIP_CELL };
    // A commander: outlined in gold
    for (int side = 0; session->commander && side < 4; side++) {
        Rectangle edge = place;
        edge.x += side == 0 ? -scale : side == 1 ? scale : 0;
        edge.y += side == 2 ? -scale : side == 3 ? scale : 0;
        DrawTexturePro(SPACE.ships_shape, cell, edge, (Vector2){ 0, 0 }, 0, KC_GOLD);
    }
    DrawTexturePro(SPACE.ships, cell, place, (Vector2){ 0, 0 }, 0, session->state == EKC_Ship_Dormant ? (Color){ 150, 150, 150, 255 } : WHITE);
}

// A ship's panel: the ship, its name over the map of its tasks and, with room,
// its state and what it is on; its gas at the right
static void KC_ShipDraw(int index, bool hovered)
{
    KC_Session *session = &APP.sessions[index];
    Rectangle lane  = KC_LaneRect(index);
    Rectangle area  = KC_LanesArea();
    if (lane.y + lane.height < area.y || lane.y > area.y + area.height) return;
    bool waits = KC_SessionWaitsForUser(session), blink = waits && fmod(GetTime(), 1.0) < 0.5;
    DrawRectangleRec(lane, KC_LANE_PANEL);
    DrawRectangleLinesEx(lane, 1, hovered ? WHITE : index == APP.session ? KC_BLOCK_ACTIVE : session->commander ? KC_GOLD : KC_BLOCK_PENDING);
    KC_ShipSprite(index);

    float line = (float)KC_PIX_LINE, gas_w = KC_PixWidth("GAS 100%") + 2;
    int lines   = lane.height + 2 >= KC_LANE_LINES(3) ? 3 : 2;
    float x     = lane.x + 3 + KC_SHIP_CELL * KC_ShipScale(index), gas_x = lane.x + lane.width - gas_w - 3, width = gas_x - x - 6;
    float block = 6, blocks_h = lane.height - 4 - line * (lines - 1);       // What the lines of text leave
    float y     = lane.y + 4, map_y = y + line - 2, last_y = lane.y + lane.height - line + 1;
    Color state_color = blink ? KC_CRT_WHITE : session->state == EKC_Ship_Dormant ? (Color){ 130, 146, 196, 255 } : KC_ShipStateColor(session->state);
    const char *state = KC_ShipStateName(session->state);
    float state_w = KC_PixWidth(state);
    // The name; the state beside it when there is no line for it
    KC_PixText(session->name, x, y, lines == 2 ? fmaxf(40, width - state_w - 6) : width, session->commander ? KC_GOLD : KC_CRT_WHITE);
    if (lines == 2) KC_PixText(state, x + width - state_w, y, 0, state_color);
    // The map and its percentage; a commander has no tasks: what it does
    if (session->commander) {
        KC_PixText(session->activity, x, floorf(map_y + (blocks_h - 10) / 2), width, KC_CRT_TEXT);
    } else {
        int percent = KC_SessionPercent(session);
        float words = KC_PixWidth("100%") + 3;
        KC_TaskBlocks(session, (Rectangle){ x, map_y, width - words, blocks_h - 1 }, block);
        KC_PixText(percent >= 0 ? TextFormat("%3d%%", percent) : " --", x + width - words + 3, floorf(map_y + (blocks_h - 10) / 2), 0,
            percent == 100 ? KC_BLOCK_DONE : percent >= 0 ? KC_CRT_WHITE : KC_BLOCK_PENDING);
    }
    if (lines == 3) {
        KC_PixText(state, x, last_y, 0, state_color);
        const char *task = session->task_count > 0 ? KC_SessionCurrentTask(session) : session->activity;
        if (!session->commander) KC_PixText(task, x + state_w + 8, last_y, fmaxf(1, width - state_w - 8), (Color){ 160, 176, 220, 255 });
    }
    // The gas: what is left of its context window
    float left = 100 - session->ctx_percent;
    KC_PixText("GAS", gas_x, y, 0, KC_CRT_TEAL);
    KC_PixText(session->ctx_known ? TextFormat("%3d%%", (int)left) : "  ?", gas_x + KC_PixWidth("GAS "), y, 0,
        !session->ctx_known ? KC_BLOCK_PENDING : left <= 15 ? KC_CRT_RED : KC_CRT_WHITE);
    KC_LeftBar((Rectangle){ gas_x, map_y + 2, gas_w - 2, fminf(14, blocks_h - 4) }, session->ctx_known ? left : 0, 1);
    if (lines == 3 && session->ctx_known)
        KC_PixText(session->ctx_size >= 1000000 ? TextFormat("%ldK/%ldM", session->ctx_tokens / 1000, session->ctx_size / 1000000)
            : TextFormat("%ldK/%ldK", session->ctx_tokens / 1000, session->ctx_size / 1000), gas_x, last_y, gas_w, (Color){ 130, 146, 196, 255 });
}
// < SHIPS

// > MUSIC
static int KC_MusicCompare(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

// The first audio file of assets/music, by name
static bool KC_MusicFind(char *out, size_t size)
{
    FilePathList files = DirectoryExists(KC_MUSIC_DIR) ? LoadDirectoryFiles(KC_MUSIC_DIR) : (FilePathList){ 0 };
    static const char *kinds = ".mp3;.ogg;.wav;.flac;.xm;.mod;.qoa";
    char *found[256];
    int count = 0;
    for (unsigned i = 0; i < files.count && count < 256; i++)
        if (IsFileExtension(files.paths[i], kinds)) found[count++] = files.paths[i];
    qsort(found, (size_t)count, sizeof(char *), KC_MusicCompare);
    if (count > 0) snprintf(out, size, "%s", found[0]);
    if (files.paths != NULL) UnloadDirectoryFiles(files);
    return count > 0;
}

void KC_MusicStart(void)
{
    char path[KC_PATH_MAX];
    // Never under a script (checks, screenshots) or with KC_SILENT: the
    // person at the computer is not interrupted
    const char *silent = getenv("KC_SILENT"), *script = getenv("KC_SCRIPT");
    if ((silent != NULL && silent[0] != '\0') || (script != NULL && script[0] != '\0')) return;
    if (APP.settings.music[0] != '\0') snprintf(path, sizeof(path), "%s", APP.settings.music);
    else if (!KC_MusicFind(path, sizeof(path))) snprintf(path, sizeof(path), "%s", KC_MUSIC_DEFAULT);
    if (!FileExists(path)) {
        KC_AppStatus(true, "No music at %s", path);
        return;
    }
    InitAudioDevice();
    SPACE.audio = IsAudioDeviceReady();
    if (!SPACE.audio) return;
    // raylib's stream is two halves of 1/30 s: a frame at the idle 30 FPS
    // empties one, and any slower frame (a file, a layout) left it silent: the
    // crackle. Two of KC_MUSIC_HALF_S are filled a frame at a time ahead
    SetAudioStreamBufferSizeDefault((int)(44100 * KC_MUSIC_HALF_S));
    SPACE.music = LoadMusicStream(path);
    SetAudioStreamBufferSizeDefault(0);
    if (!IsMusicValid(SPACE.music)) {
        KC_AppStatus(true, "Cannot play %s", KC_Basename(path));
        return;
    }
    SPACE.music.looping = true;
    SetMusicVolume(SPACE.music, APP.settings.music_volume);
    PlayMusicStream(SPACE.music);
    SPACE.playing = APP.settings.music_on && APP.settings.music_volume > 0;
    if (!SPACE.playing) PauseMusicStream(SPACE.music);
}

void KC_MusicUpdate(void)
{
    if (SPACE.audio && IsMusicValid(SPACE.music)) UpdateMusicStream(SPACE.music);
}

void KC_MusicToggle(void)
{
    // The choice is kept in settings.ini even when nothing plays (a script, KC_SILENT)
    APP.settings.music_on = !APP.settings.music_on;
    if (APP.settings.music_on && APP.settings.music_volume <= 0) APP.settings.music_volume = 0.5f;
    KC_SettingsSave(&APP.settings);
    if (SPACE.audio && IsMusicValid(SPACE.music)) {
        SPACE.playing = APP.settings.music_on;
        if (SPACE.playing) {
            SetMusicVolume(SPACE.music, APP.settings.music_volume);
            ResumeMusicStream(SPACE.music);
        } else {
            PauseMusicStream(SPACE.music);
        }
    } else if (APP.settings.music_on && SPACE.audio) {
        KC_AppStatus(true, "No music: put a file in %s or set [sound] music in settings.ini", KC_MUSIC_DIR);
        return;
    }
    KC_AppStatus(false, APP.settings.music_on ? "Music on" : "Music off");
}

void KC_MusicStop(void)
{
    if (IsMusicValid(SPACE.music)) UnloadMusicStream(SPACE.music);
    if (SPACE.audio) CloseAudioDevice();
    SPACE.audio = false;
}
// < MUSIC

// > IDE WINDOWS
// Shown and in front; a click again when it is in front minimizes it. Just
// under the cockpit of the button it is in sight too, but not when that one is
// maximized: it covers it
static void KC_SpaceToggleWindow(int id, void (*open)(void))
{
    GUI_Window *window = GUI_GetWindow(id), *front = GUI_GetWindowByZindex(0);
    int in_sight = front != NULL && front->maximized ? 0 : 1;
    if (window == NULL)                     open();
    else if (window->minimized)             { GUI_RestoreWindow(id); GUI_RaiseWindow(id); }
    else if (GUI_GetWindowZ(id) <= in_sight) GUI_MinimizeWindow(id);
    else                                    GUI_RaiseWindow(id);
}

static void KC_SpaceOpenEditor(void)
{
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
    KC_DiffShow(KC_GIT_SHIP);
}

// The buttons act on their ship: it becomes the selected one (its worktree
// the open project) first
void KC_SpaceButton(int index, EKC_Button button)
{
    if (index < 0 || index >= APP.session_count) return;
    KC_Session *session = &APP.sessions[index];
    if (button == EKC_Button_Integrate) { KC_AppSetIntegrate(index, !session->integrate); return; }
    if (button == EKC_Button_Rename)    { KC_SpaceOpenRename(index); return; }
    // To the commander, in the next frame (as Talk to commander)
    if (button == EKC_Button_Status || button == EKC_Button_Clean) {
        SPACE.talk_request  = true;
        SPACE.talk_text     = button == EKC_Button_Status ? KC_COMMANDER_PROMPT : KC_COMMANDER_CLEAN;
        return;
    }
    if (APP.session != index || !APP.project_open) KC_AppEnterSession(index);
    bool here = APP.project_open && strcmp(APP.project, session->dir) == 0;
    if (!here && button != EKC_Button_Hangar) {
        KC_AppStatus(true, "%s: its worktree is not ready yet", session->name);
        return;
    }
    switch (button) {
    case EKC_Button_Build:  KC_AppRunCommand(EKC_Cmd_Build); break;
    case EKC_Button_Run:
        if (KC_AppShipRun(index) == EKC_ShipRun_Integrated) KC_AppRunIntegrated();
        else KC_AppRunCommand(EKC_Cmd_Run);
        break;
    case EKC_Button_Test:   KC_AppRunCommand(EKC_Cmd_Test); break;
    case EKC_Button_Stop:   KC_AppStop(); break;
    case EKC_Button_Code: {
        // The editor floats over the cockpits; the project stays in its slot
        KC_SpaceToggleWindow(KC_WIN_ID(EKC_Win_Editor), KC_SpaceOpenEditor);
        GUI_Window *editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
        if (editor != NULL && !editor->minimized) APP.editor_focus_request = APP.doc_count > 0;
        break;
    }
    case EKC_Button_Diff:
        // It has a commit, or another ship's: this one's work
        if (strcmp(KC_DIFF.hash, KC_GIT_SHIP) != 0 || strcmp(KC_DIFF.dir, APP.project) != 0) KC_SpaceOpenDiff();
        else KC_SpaceToggleWindow(KC_DIFF_ID, KC_SpaceOpenDiff);
        break;
    case EKC_Button_Terminal: {
        // Claude Code's screen is here already: the ship's shells then
        if (SPACE.cockpits[index].embedded && session->term >= 0) {
            GUI_Window *terminal = GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal));
            bool shown = terminal != NULL && !terminal->minimized;
            for (int i = 0; i < APP.term_count && KC_AppSelectedTerminal() == &APP.terms[session->term]; i++)
                if (APP.term_order[i] != session->term) APP.term_selected = i;
            if (!shown && KC_AppSelectedTerminal() == &APP.terms[session->term]) { KC_AppNewTerminal("shell", NULL); break; }
            KC_SpaceToggleWindow(KC_WIN_ID(EKC_Win_Terminal), KC_SpaceOpenTerminal);
            APP.term_focus_request = !shown;
            break;
        }
        KC_SpaceToggleWindow(KC_WIN_ID(EKC_Win_Terminal), KC_SpaceOpenTerminal);
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal));
        for (int i = 0; window != NULL && !window->minimized && i < APP.term_count; i++)
            if (APP.term_order[i] == session->term) {
                APP.term_selected       = i;
                APP.term_focus_request  = true;
            }
        break;
    }
    case EKC_Button_Hangar: KC_SpaceSetHangar(index, !session->hangar); break;
    case EKC_Button_Restart:
        // Its own version asks first; integrated, the main checkout's
        if (KC_AppShipRun(index) == EKC_ShipRun_Restart) KC_AppRestartAsk(index);
        else KC_AppRunIntegrated();
        break;
    default: break;
    }
}
// < IDE WINDOWS

// > COCKPIT WINDOWS
bool KC_SpaceCockpitShown(int index)
{
    GUI_Window *window = GUI_GetWindow(KC_SHIP_WIN_ID(index));
    return window != NULL && !window->minimized;
}

int KC_SpaceCockpitOfTerm(int slot)
{
    for (int i = 0; i < APP.session_count; i++)
        if (APP.sessions[i].term == slot && SPACE.cockpits[i].embedded && KC_SpaceCockpitShown(i)) return i;
    return -1;
}

void KC_SpaceSetScreen(int index, int screen)
{
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    cockpit->screen         = screen;
    cockpit->screen_focus   = screen == 2;
    if (screen == 1) cockpit->embedded = false;
    if (screen == 2) KC_AppEnterSession(index);     // Claude Code resumes if it was not running
}

// Claude Code's screen instead of the conversation: asked for, or by itself
// when there is room for it
static bool KC_CockpitEmbeds(int index, float width)
{
    const KC_Session *session = &APP.sessions[index];
    const KC_Cockpit *cockpit = &SPACE.cockpits[index];
    if (session->term < 0 || !APP.terms[session->term].running || cockpit->screen == 1) return false;
    return cockpit->screen == 2 || (!cockpit->art && width >= KC_SCREEN_MIN_COLS * APP.mono.cw);
}

// A cockpit into one of the two cockpit slots: a free one, or the one
// whose cockpit was in front less recently (that one goes away, its session
// on). A maximized or a floating one shown stays as it is.
static void KC_SpaceDockCockpit(int id)
{
    GUI_Window *window = GUI_GetWindow(id);
    if (window == NULL || window->maximized) return;
    if (window->docked && (window->dock_slot == KC_SLOT_AGENT_A || window->dock_slot == KC_SLOT_AGENT_B)) return;
    int slot = GUI_GetDockedWindow(KC_SLOT_AGENT_A) == 0 ? KC_SLOT_AGENT_A : GUI_GetDockedWindow(KC_SLOT_AGENT_B) == 0 ? KC_SLOT_AGENT_B : -1;
    if (slot < 0) {
        int a = GUI_GetDockedWindow(KC_SLOT_AGENT_A), b = GUI_GetDockedWindow(KC_SLOT_AGENT_B);
        slot = GUI_GetWindowZ(a) > GUI_GetWindowZ(b) ? KC_SLOT_AGENT_A : KC_SLOT_AGENT_B;
        int away = GUI_GetDockedWindow(slot);
        GUI_UndockWindow(away);
        GUI_MinimizeWindow(away);
    }
    GUI_DockWindow(id, slot);
}

void KC_SpaceOpenCockpit(int index)
{
    if (index < 0 || index >= APP.session_count) return;
    int id = KC_SHIP_WIN_ID(index);
    bool shown = KC_SpaceCockpitShown(index);
    if (GUI_GetWindow(id) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(id, KC_CockpitContents);
        opt.title           = APP.sessions[index].name;
        opt.colors          = APP.sessions[index].commander ? KC_LOOK_TITLE_GOLD : KC_LOOK_TITLE_LIGHT;
        opt.focused_face    = false;
        opt.shape           = (Rectangle){ 40, 40, 800, 640 };
        GUI_OpenWindowOpt(opt);
    }
    if (!SPACE.cockpits[index].mode_set) {
        SPACE.cockpits[index].show_art  = APP.settings.cockpit_art;
        SPACE.cockpits[index].mode_set  = true;
    }
    GUI_RestoreWindow(id);
    GUI_RaiseWindow(id);
    if (!shown) KC_SpaceDockCockpit(id);
    KC_AppEnterSession(index);
}

void KC_SpaceCloseCockpit(int index)
{
    int id = KC_SHIP_WIN_ID(index);
    // The keyboard stays where it is, unless it was in this cockpit: a
    // commander's order may come while the user writes in another
    void *focus = GUI_CTX.temp->control_focus_ptr;
    if (focus == SPACE.cockpits[index].input || (APP.sessions[index].term >= 0 && focus == KC_TERMINAL_FOCUS(APP.sessions[index].term))) GUI_SetFocus(NULL);
    if (GUI_GetWindow(id) != NULL) {
        GUI_UndockWindow(id);       // Its slot free for another
        GUI_MinimizeWindow(id);
    }
}

// The art of ship i's cockpit, 640x480: space, the Earth through the
// windshield where the ship is, the cockpit, its lamps
static void KC_CockpitScene(int index)
{
    KC_Session *session = &APP.sessions[index];
    KC_ShipView *ship   = &SPACE.ships_view[index];
    ClearBackground(BLACK);
    if (IsTextureValid(SPACE.space)) DrawTexture(SPACE.space, 0, 0, WHITE);
    Rectangle glass = SPACE.windshield;
    int diameter = ship->radius > 0.75f ? 48 : ship->radius > 0.45f ? 96 : ship->radius > 0.15f ? 192 : 320;
    float sway = sinf(ship->angle) * glass.width * 0.22f;
    KC_SpaceEarth((Vector2){ glass.x + glass.width / 2 + sway, glass.y + glass.height * 0.55f + diameter * 0.25f }, diameter);
    if (IsTextureValid(SPACE.cockpit)) DrawTexture(SPACE.cockpit, 0, 0, WHITE);
    else {
        DrawRectangle(0, (int)(glass.y + glass.height), KC_SPACE_W, KC_SPACE_H, KC_HULL_COLOR);
    }
    if (!IsTextureValid(SPACE.lights)) return;
    bool blink = fmod(GetTime(), 1.6) < 0.8;
    // Lamp: 0 off, 1 green, 2 amber, 3 red, 4 blue
    int lamps[8] = {
        session->term >= 0 && APP.terms[session->term].running ? 1 : 0,
        session->state == EKC_Ship_Working ? 4 : 0,
        (session->state == EKC_Ship_Waiting || session->state == EKC_Ship_Ready) && blink ? 2 : 0,
        session->state == EKC_Ship_Permission && blink ? 3 : 0,
        session->files > 0 ? 2 : 0,
        session->git_ok ? 1 : 0,
        session->task_count > 0 ? 4 : 0,
        session->worktree ? 1 : 0,
    };
    for (int i = 0; i < SPACE.light_count; i++)
        DrawTextureRec(SPACE.lights, (Rectangle){ (float)lamps[i % 8] * KC_LIGHT_CELL, 0, KC_LIGHT_CELL, KC_LIGHT_CELL }, SPACE.light_at[i], WHITE);
}

// > MONITOR TEXT
// The monitors' text is the IDE's monospaced text (KC_Mono: Unifont, or the
// pixel font by choice), at the screen's resolution, over the scaled art
static float KC_ScreenText(const char *text, float x, float y, float max_x, Color color)
{
    char line[1024];
    snprintf(line, sizeof(line), "%s", text);
    for (char *p = line; *p; p++) if (*p == '\n' || *p == '\t' || *p == '\r') *p = ' ';
    return KC_MonoText(&APP.mono, line, x, y, max_x, color);
}

// Text in the middle of a box
static void KC_ScreenCentered(const char *text, Rectangle box, Color color)
{
    int count = 0;
    for (const char *p = text; *p; ) { int bytes = 0; GetCodepointNext(p, &bytes); p += bytes; count++; }
    float width = count * APP.mono.cw;
    KC_ScreenText(text, floorf(box.x + (box.width - width) / 2), floorf(box.y + (box.height - APP.mono.ch) / 2), box.x + box.width, color);
}

// Word wrap in columns: calls `line` with each line; returns the count
static int KC_ScreenWrap(const char *text, int columns, void (*line)(const char *, void *), void *user)
{
    int count = 0;
    if (columns < 4) columns = 4;
    const char *p = text;
    while (*p != '\0') {
        const char *start = p, *cut = NULL;
        int cells = 0;
        while (*p != '\0' && *p != '\n' && cells < columns) {
            if (*p == ' ') cut = p;
            p += KC_PixCharBytes(p);
            cells++;
        }
        const char *end = p;
        if (*p != '\0' && *p != '\n' && cut != NULL && cut > start) { end = cut; p = cut + 1; }
        else if (*p == '\n') p++;
        char row[1024];
        snprintf(row, sizeof(row), "%.*s", (int)(end - start), start);
        if (line != NULL) line(row, user);
        count++;
    }
    return count;
}

typedef struct {
    Rectangle   area;
    float       y;
    int         skip;       // Lines scrolled away above
    Color       color;
    const char  *mark;      // Before its first line
} KC_ScreenWrapDraw;

static void KC_ScreenWrapLine(const char *text, void *user)
{
    KC_ScreenWrapDraw *draw = user;
    if (draw->skip > 0) { draw->skip--; draw->mark = NULL; return; }
    if (draw->y + APP.mono.ch > draw->area.y + draw->area.height + 1) return;
    if (draw->mark != NULL) KC_ScreenText(draw->mark, draw->area.x, draw->y, draw->area.x + 2 * APP.mono.cw, KC_CRT_DIM);
    draw->mark = NULL;
    KC_ScreenText(text, draw->area.x + 2 * APP.mono.cw, draw->y, draw->area.x + draw->area.width, draw->color);
    draw->y += APP.mono.ch;
}

// The last lines of a terminal with text, in `area`
static void KC_TermTail(KC_Terminal *term, Rectangle area, Color color)
{
    int rows = (int)(area.height / APP.mono.ch);
    if (rows < 1) return;
    char lines[64][256];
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
        KC_ScreenText(lines[i], area.x, area.y + (count - 1 - i) * APP.mono.ch, area.x + area.width, color);
}

static void KC_ScreenBar(Rectangle bar, int done, int total, bool unknown)
{
    DrawRectangleLinesEx(bar, 1, KC_CRT_DIM);
    Rectangle inner = { bar.x + 3, bar.y + 3, bar.width - 6, bar.height - 6 };
    if (unknown) {
        // Activity without a measure: a block that sweeps, slowly
        float t = (float)fmod(GetTime() * 0.25, 2.0);
        float x = inner.x + (t < 1 ? t : 2 - t) * (inner.width - 24);
        DrawRectangleRec((Rectangle){ x, inner.y, 24, inner.height }, KC_CRT_TEAL);
        return;
    }
    if (total <= 0) return;
    float step = 6, cells = floorf(inner.width / step);
    int lit = (int)(cells * done / total);
    for (int i = 0; i < lit; i++) DrawRectangleRec((Rectangle){ inner.x + i * step, inner.y, step - 2, inner.height }, KC_CRT_TEXT);
}

static Color KC_ScreenTitle(Rectangle screen, const char *title)
{
    DrawRectangleRec(screen, KC_CRT_BG);
    Rectangle bar = { screen.x, screen.y, screen.width, APP.mono.ch + 2 };
    DrawRectangleRec(bar, KC_SCREEN.title);
    KC_ScreenText(title, bar.x + 4, bar.y + 1, bar.x + bar.width - 4, KC_CRT_TEAL);
    return KC_CRT_TEAL;
}
// < MONITOR TEXT

// > MONITORS
// The images its messages name: a click opens one in the image window
static void KC_ImagesRow(int index)
{
    static char images[16][KC_PATH_MAX];
    int count = KC_SessionImages(&APP.sessions[index], images, 16);
    if (count == 0) return;
    int shown = count < 4 ? count : 4;
    GUI_GridForCols(shown + 1, APP.mono.ch + 8);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), TextFormat("Images %d", count));
    for (int i = 0; i < shown; i++)
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_KairosSky), KC_Basename(images[i]), NULL)) KC_SpaceOpenImage(index, i);
}

// > TALK
// The music waits while the microphone is open
static void KC_TalkListening(bool listening)
{
    if (!SPACE.audio || !SPACE.playing || !IsMusicValid(SPACE.music)) return;
    if (listening)  PauseMusicStream(SPACE.music);
    else            ResumeMusicStream(SPACE.music);
}

// Talking while it waits for an answer: what is said may not arrive
static void KC_TalkWarnDialog(int index)
{
    const KC_Session *session = &APP.sessions[index];
    KC_AppStatus(true, session->question ? "%s asks you something: answer it first, what you say may not arrive until then"
                                         : "%s waits for an authorization: answer it first, what you say may not arrive until then", session->name);
}

// Nothing heard since it listens: Talk says so. Not a pause after words
bool KC_SpaceVoiceDeaf(void)
{
    return SPACE.voice.state == EKC_Voice_Recording && SPACE.voice.loud == 0 && SPACE.voice.quiet >= KC_VOICE_DEAF;
}

// What its Talk does now: the dictation may be another's
static EKC_Voice KC_TalkState(int index)
{
    return SPACE.voice_ship == index ? SPACE.voice.state : EKC_Voice_Idle;
}

void KC_SpaceTalk(int index)
{
    if (SPACE.voice_choose) {
        KC_AppStatus(true, "Choose first what to do with what you said");
    } else if (SPACE.voice.state != EKC_Voice_Idle && SPACE.voice_ship != index) {
        KC_AppStatus(true, "Talk is in use in %s", SPACE.voice_ship == KC_TALK_NEW_SHIP ? "New ship"
            : SPACE.voice_ship == KC_TALK_BACKLOG ? "Tasks" : APP.sessions[SPACE.voice_ship].name);
    } else if (SPACE.voice.state == EKC_Voice_Recording) {
        KC_VoiceStop(&SPACE.voice);
        KC_TalkListening(false);
    } else if (SPACE.voice.state == EKC_Voice_Idle) {
        bool ship           = index >= 0;
        SPACE.voice_ship    = index;
        SPACE.voice_screen  = ship && SPACE.cockpits[index].embedded;
        SPACE.voice_text[0] = '\0';
        // Written apart, never over the field: then into it (KC_TalkPut)
        SPACE.voice_field   = SPACE.voice_screen ? NULL : ship ? SPACE.cockpits[index].input
                            : index == KC_TALK_BACKLOG ? SPACE.backlog_input : SPACE.new_prompt;
        SPACE.voice_field_size = SPACE.voice_screen ? 0 : ship ? sizeof(SPACE.cockpits[index].input)
                            : index == KC_TALK_BACKLOG ? sizeof(SPACE.backlog_input) : sizeof(SPACE.new_prompt);
        if (KC_VoiceStart(&SPACE.voice, SPACE.voice_text, sizeof(SPACE.voice_text), GetTime())) KC_TalkListening(true);
        else KC_AppStatus(true, "%s", SPACE.voice.error);
    }
}

// What was said, into Claude Code's prompt as a paste, without Enter. Not
// into a question of its: then, or when it ended, it waits in the field.
static void KC_TalkToScreen(int index)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    if (session->term >= 0 && APP.terms[session->term].running && session->state != EKC_Ship_Permission) {
        KC_TermPaste(&APP.terms[session->term], TextFormat("%s ", SPACE.voice_text));
        APP.term_view[session->term] = 0;
        if (GUI_CTX.temp->control_focus_ptr == NULL && cockpit->embedded) cockpit->screen_focus = true;
        return;
    }
    size_t used = strlen(cockpit->input);
    snprintf(cockpit->input + used, sizeof(cockpit->input) - used, "%s%s", used > 0 ? " " : "", SPACE.voice_text);
    KC_AppStatus(false, "%s: what you said is in Screen: Chat, not sent", session->name);
}

// Nothing but spaces in it
static bool KC_TalkFieldEmpty(const char *field)
{
    for (; *field != '\0'; field++) if (*field != ' ' && *field != '\n' && *field != '\t') return false;
    return true;
}

// What was said into its field: after what there was, or instead of it.
// With `focus`, the caret after it
static void KC_TalkPut(bool add, bool focus)
{
    char *field = SPACE.voice_field;
    size_t size = SPACE.voice_field_size;
    if (field == NULL || size == 0) return;
    size_t used = add ? strlen(field) : 0;
    bool gap    = used > 0 && field[used - 1] != ' ' && field[used - 1] != '\n';
    if (used + (gap ? 1 : 0) >= size - 1) return;
    if (gap) field[used++] = ' ';
    size_t room = size - used - 1, at = strlen(SPACE.voice_text);
    if (at > room) {
        at = room;
        while (at > 0 && ((unsigned char)SPACE.voice_text[at] & 0xC0) == 0x80) at--;    // Not half a character
    }
    memcpy(field + used, SPACE.voice_text, at);
    field[used + at] = '\0';
    if (!focus) return;
    if (GUI_CTX.temp->control_focus_ptr == NULL) GUI_SetFocus(field);
    if (GUI_IsFocused(field)) {
        GUI_FocusStatus *focus_status = &GUI_CTX.temp->focus_status;
        focus_status->blink_cursor = focus_status->select_anchor = (int)strlen(field);
    }
}

void KC_SpaceTalkChoose(bool add)
{
    if (!SPACE.voice_choose) return;
    SPACE.voice_choose = false;
    GUI_ModalClose();
    GUI_SetFocus(NULL);
    KC_TalkPut(add, true);
}

// Where it goes, said in the modal
static const char *KC_TalkFieldName(void)
{
    int index = SPACE.voice_ship;
    return index == KC_TALK_NEW_SHIP ? "New ship's prompt" : index == KC_TALK_BACKLOG ? "The Tasks field"
         : index >= 0 && index < APP.session_count ? TextFormat("%s's field", APP.sessions[index].name) : "The field";
}

static void KC_TalkChoiceContents(void)
{
    float width = fminf(620, GetScreenWidth() - 40.0f), row = KC_ROW_H, height = row * 5 + 16;
    Rectangle panel = { floorf((GetScreenWidth() - width) / 2), floorf((GetScreenHeight() - height) / 2), width, height };
    GUI_ThemeColors colors = GUI_GetThemeColors(KC_LOOK_WINDOWS);
    DrawRectangleRec(panel, colors.bg_color_1);
    GUI_DrawBorders(panel, (Color){ 16, 16, 18, 255 }, (Color){ 16, 16, 18, 255 }, 2, false);
    Rectangle line = { panel.x + 8, panel.y + 8, panel.width - 16, row };
    GUI_Text(GUI_MakeBox(line), TextFormat("%s has text already. What you said:", KC_TalkFieldName()));
    line.y += row;
    size_t said = strlen(SPACE.voice_text);
    GUI_Text(GUI_MakeBox(line), TextFormat("\"%.*s%s\"", said > 70 ? 70 : (int)said, SPACE.voice_text, said > 70 ? "..." : ""));
    line.y += row * 1.5f;
    float half = floorf((line.width - 8) / 2);
    SPACE.choose_new_rect = (Rectangle){ line.x, line.y, half, row * 1.5f };
    SPACE.choose_add_rect = (Rectangle){ line.x + half + 8, line.y, line.width - half - 8, row * 1.5f };
    bool replace = GUI_Button(GUI_MakeBox(SPACE.choose_new_rect), "Only the new", NULL);
    bool add     = GUI_Button(GUI_MakeBoxColor(SPACE.choose_add_rect, EGUI_ThemeColor_Green), "Add at the end (Enter)", NULL)
                || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (add || replace) KC_SpaceTalkChoose(add);
}

void KC_SpaceTalkChoice(void)
{
    if (!SPACE.voice_choose) return;
    if (!GUI_OverlayOpenedBy(&SPACE.voice_choose)) GUI_ModalOpen(&SPACE.voice_choose);
    GUI_ResetStyleDefaults();
    GUI_Modal(&SPACE.voice_choose, KC_TalkChoiceContents);
}

// What was said goes into its field, the caret after it. Nobody listens
// behind a closed window; what was already said is still written.
void KC_SpaceVoicePoll(void)
{
    if (SPACE.voice.state == EKC_Voice_Idle) return;
    int index           = SPACE.voice_ship;
    GUI_Window *window  = GUI_GetWindow(index == KC_TALK_NEW_SHIP ? KC_NEW_SHIP_ID : index == KC_TALK_BACKLOG ? KC_ORBIT_ID : KC_SHIP_WIN_ID(index));
    bool recording      = SPACE.voice.state == EKC_Voice_Recording;
    bool away           = window == NULL || window->minimized || (index == KC_TALK_BACKLOG && SPACE.orbit_tab != 3);
    if (away && recording) {
        KC_VoiceCancel(&SPACE.voice);
    } else if (KC_VoicePoll(&SPACE.voice, GetTime())) {
        if (SPACE.voice.error[0] != '\0') {
            KC_AppStatus(true, "%s", SPACE.voice.error);
            SPACE.voice_failed = GetTime();
        } else if (SPACE.voice_screen) KC_TalkToScreen(index);
        else if (KC_TalkFieldEmpty(SPACE.voice_field)) KC_TalkPut(false, !away);
        else SPACE.voice_choose = true;
    }
    if (recording && SPACE.voice.state != EKC_Voice_Recording) KC_TalkListening(false);
    // Talking to a ship that asks something, from the start or since it
    // asked: once, while it listens
    static bool warned;
    bool asks = recording && index >= 0 && APP.sessions[index].state == EKC_Ship_Permission;
    if (asks && !warned) KC_TalkWarnDialog(index);
    warned = asks || (warned && recording);
}

static void KC_TalkButton(int index, Rectangle shape)
{
    EKC_Voice voice = KC_TalkState(index);
    bool recording  = voice == EKC_Voice_Recording;
    int seconds     = (int)(GetTime() - SPACE.voice.started);
    // Said here, while it can still be mended, not only in the menu bar
    bool deaf       = recording && KC_SpaceVoiceDeaf();
    bool failed     = SPACE.voice_ship == index && SPACE.voice.error[0] != '\0' && GetTime() - SPACE.voice_failed < 8;
    // Its light, at the left, is on while the microphone hears something
    bool lit        = recording && SPACE.voice.loud > 0 && SPACE.voice.quiet < 3;
    float lamp      = recording ? fminf(shape.height - 6, 14) : 0;
    if (GUI_Button(GUI_MakeBoxColor(shape, recording ? EGUI_ThemeColor_Red : EGUI_ThemeColor_Orange),
            recording ? deaf ? "  No sound" : TextFormat("  Stop %d:%02d", seconds / 60, seconds % 60) : voice != EKC_Voice_Idle ? "Writing..." : failed ? "Not written" : "Talk", NULL))
        KC_SpaceTalk(index);
    if (lamp > 0) {
        Vector2 center = { shape.x + 4 + lamp / 2, shape.y + shape.height / 2 };
        DrawCircleV(center, lamp / 2, BLACK);
        DrawCircleV(center, lamp / 2 - 1, lit ? (Color){ 140, 255, 110, 255 } : (Color){ 70, 30, 30, 255 });
    }
}

// < TALK

// Send with Claude Code's screen: what waits in the conversation's field, or
// Enter for what is in its prompt. Never the answer to an authorization.
static void KC_CockpitSend(int index)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    cockpit->screen_focus = true;
    if (KC_TalkState(index) != EKC_Voice_Idle) KC_AppStatus(true, "Still writing what you said");
    else if (cockpit->input[0] != '\0') {
        KC_AppEnterSession(index);
        if (KC_SpaceSend(cockpit->input)) cockpit->input[0] = '\0';
    }
    else if (session->state == EKC_Ship_Permission) KC_AppStatus(true, "%s asks something: answer it in its screen", session->name);
    else KC_TermKey(&APP.terms[session->term], VTERM_KEY_ENTER, VTERM_MOD_NONE);
}

// The rest of the main monitor with Claude Code's own screen: what is
// written goes straight to it, its dialogs are answered there. Under it, an
// instruction of the conversation's field not there yet, the images, Talk and Send
static void KC_CockpitTerminal(int index)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    float row = APP.mono.ch + 2;
    char probe[1][KC_PATH_MAX];
    bool with_images = KC_SessionImages(session, probe, 1) > 0;
    bool queued = session->outbox_state == EKC_Outbox_Queued || session->outbox_state == EKC_Outbox_Typed;
    bool unsent = queued || cockpit->input[0] != '\0';
    GUI_GridForXY(0, -row, (with_images ? row + 6 : 0) + (unsent ? row : 0) + KC_ROW_H + 4);
    cockpit->screen_rect = GUI_GridNextY();
    if (cockpit->screen_focus) {
        GUI_CTX.temp->control_focus_ptr = KC_TERMINAL_FOCUS(session->term);
        cockpit->screen_focus = false;
    }
    KC_TerminalScreen(session->term, cockpit->screen_rect);
    if (unsent) {
        GUI_GridForXY(0, row, 0);
        Rectangle line = GUI_GridNextY();
        KC_ScreenText(queued ? TextFormat("[waits for Claude Code] %s", session->outbox) : TextFormat("[not sent, in Screen: Chat] %s", cockpit->input),
            line.x, line.y, line.x + line.width, KC_CRT_DIM);
    }
    KC_ImagesRow(index);
    GUI_GridForCols(2, KC_ROW_H);
    cockpit->talk_rect = GUI_GridNextX();
    KC_TalkButton(index, cockpit->talk_rect);
    cockpit->send_rect = GUI_GridNextX();
    if (GUI_Button(GUI_MakeBoxColor(cockpit->send_rect, EGUI_ThemeColor_Green), "Send", NULL)) KC_CockpitSend(index);
}

static void KC_ScreenButton(int index, Rectangle shape)
{
    bool embedded = SPACE.cockpits[index].embedded;
    SPACE.cockpits[index].screen_button = shape;
    if (GUI_Button(GUI_MakeBox(shape), embedded ? "Screen: Claude" : "Screen: Chat", NULL)) KC_SpaceSetScreen(index, embedded ? 1 : 2);
}

// The map of its tasks and their percentage, then a row per task, "2 [IN
// PROGRESS] its text"; a click on one with subtasks shows them. At most
// `max_rows` in sight, the one in progress among them; the wheel moves them
static void KC_CockpitTasks(int index, int max_rows)
{
    const KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    float row = APP.mono.ch + 2, cw = APP.mono.cw;
    int done, total, percent = KC_SessionPercent(session);
    KC_SessionProgress(session, &done, &total);
    float size = 6 * fmaxf(1, floorf(APP.mono.scale));
    GUI_GridForXY(0, 2 * (size + size / 6) + 6, 0);
    Rectangle map = GUI_GridNextY();
    const char *words = total > 0 ? TextFormat("%d%%  %d/%d OK", percent, done, total) : "no tasks reported";
    float words_w = (strlen(words) + 1) * cw;
    DrawRectangleRec(map, KC_BLOCK_PANEL);
    KC_TaskBlocks(session, (Rectangle){ map.x + 4, map.y + 1, map.width - words_w - 8, map.height - 2 }, size);
    KC_ScreenText(words, map.x + map.width - words_w + cw / 2, floorf(map.y + (map.height - APP.mono.ch) / 2), map.x + map.width,
        percent == 100 ? KC_BLOCK_DONE : total > 0 ? WHITE : (Color){ 160, 176, 220, 255 });
    cockpit->tasks_rect = (Rectangle){ 0 };
    if (total != cockpit->tasks_total) {        // Another list: nobody asked for its subtasks
        cockpit->tasks_total = total;
        cockpit->tasks_open  = 0;
        cockpit->tasks_moved = false;
    }
    if (total == 0) return;

    // The rows: the tasks, and the subtasks of the open ones
    int rows[KC_MAX_TASKS], numbers[KC_MAX_TASKS], count = 0, number = 0, focus = -1;
    for (int i = 0; i < session->task_count; i++) {
        if (!session->tasks[i].sub) number++;
        else if (!(cockpit->tasks_open >> (number - 1) & 1)) continue;
        if (session->tasks[i].state == EKC_Task_Active) focus = count;
        rows[count]     = i;
        numbers[count]  = number;
        count++;
    }
    int shown = count < max_rows ? count : max_rows;
    GUI_GridForXY(0, shown * row, 0);
    Rectangle list = GUI_GridNextY();
    cockpit->tasks_rect = list;
    bool over = GUI_CheckCollisionCursorControlWin(list);
    if (over && count > shown) {
        GUI_CTX.temp->window_wheel_child = true;
        float wheel = GetMouseWheelMove();
        if (wheel != 0) { cockpit->tasks_moved = true; cockpit->tasks_first -= wheel > 0 ? 1 : -1; }
    }
    if (!cockpit->tasks_moved) cockpit->tasks_first = focus >= shown - 1 ? focus - shown + 2 : 0;      // And the next one
    cockpit->tasks_first = (int)Clamp((float)cockpit->tasks_first, 0, (float)(count - shown));
    if (count <= shown) cockpit->tasks_moved = false;
    float end = list.x + list.width - (count > shown ? 8 : 0);
    for (int k = 0; k < shown; k++) {
        const KC_Task *task = &session->tasks[rows[cockpit->tasks_first + k]];
        int n = numbers[cockpit->tasks_first + k], subs_done, subs = task->sub ? 0 : KC_TaskSubs(session, rows[cockpit->tasks_first + k], &subs_done);
        Rectangle line = { list.x, list.y + k * row, end - list.x, row };
        bool under = over && subs > 0 && CheckCollisionPointRec(GetMousePosition(), line);
        if (under) DrawRectangleRec(line, KC_SCREEN.title);
        if (under && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) cockpit->tasks_open ^= 1ull << (n - 1);
        float x = line.x + (task->sub ? 6 : 0) * cw, y = line.y + 1;
        if (!task->sub) KC_ScreenText(TextFormat("%2d", n), x, y, x + 2 * cw, KC_CRT_DIM);
        x += (task->sub ? 0 : 3) * cw;
        Color color = task->state == EKC_Task_Done ? KC_CRT_GREEN : task->state == EKC_Task_Failed ? KC_CRT_RED
                    : task->state == EKC_Task_Active ? KC_BLOCK_ACTIVE : KC_CRT_DIM;
        KC_ScreenText(TextFormat("[%s]", KC_TaskStateName(task->state)), x, y, end, color);
        x += 14 * cw;
        const char *more = subs > 0 ? TextFormat(" %s %d/%d", cockpit->tasks_open >> (n - 1) & 1 ? "-" : "+", subs_done, subs) : "";
        float more_x = end - strlen(more) * cw;
        KC_ScreenText(more, more_x, y, end, KC_CRT_TEAL);
        KC_ScreenText(task->state == EKC_Task_Active && task->active[0] ? task->active : task->text, x, y, subs > 0 ? fmaxf(x, more_x) : end,
            task->state == EKC_Task_Active ? KC_CRT_WHITE : task->state == EKC_Task_Pending ? KC_CRT_DIM : KC_CRT_TEXT);
    }
    if (count > shown) {
        DrawRectangleRec((Rectangle){ end + 3, list.y, 4, list.height }, KC_SCREEN.title);
        DrawRectangleRec((Rectangle){ end + 3, list.y + list.height * cockpit->tasks_first / count, 4, list.height * shown / count }, KC_CRT_TEXT);
    }
}

// The main monitor, laid out with the grid: the ship and its state, the
// progress, the tasks, the activity, the conversation, the authorization and
// the instruction field
static void KC_MainScreen(int index, Rectangle screen)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    float row = APP.mono.ch + 2, cw = APP.mono.cw;
    DrawRectangleRec(screen, KC_CRT_BG);
    GUI_GridReset((Rectangle){ screen.x + 6, screen.y + 4, screen.width - 12, screen.height - 8 });

    // The ship, its state in its color, its gas (what is left of the context window)
    // Compact, the window's title has its name
    GUI_GridForCols(cockpit->art ? 3 : 2, row + 4);
    if (cockpit->art) {
        Rectangle name = GUI_GridNextX();
        KC_ScreenText(session->name, name.x, name.y + 2, name.x + name.width - cw, KC_CRT_WHITE);
    }
    Rectangle state = GUI_GridNextX(), gas = GUI_GridNextX();
    bool blink = KC_SessionWaitsForUser(session) && fmod(GetTime(), 1.2) < 0.6;
    DrawRectangleRec(state, blink ? KC_CRT_WHITE : KC_ShipStateColor(session->state));
    KC_ScreenCentered(KC_ShipStateName(session->state), state, KC_CRT_BG);
    if (session->ctx_known) {
        float left = 100 - session->ctx_percent;
        const char *words = TextFormat("GAS %d%%", (int)left);
        KC_ScreenText(words, gas.x + cw, gas.y + 2, gas.x + gas.width, left <= 15 ? KC_CRT_RED : KC_CRT_WHITE);
        float x = gas.x + (strlen(words) + 2) * cw;
        const char *tokens = TextFormat("%ldK/%ldK", session->ctx_tokens / 1000, session->ctx_size / 1000);
        bool room = gas.x + gas.width - x > (strlen(tokens) + 6) * cw;
        float end = gas.x + gas.width - (room ? (strlen(tokens) + 1) * cw : 0);
        if (end - x > 2 * cw) KC_LeftBar((Rectangle){ x, gas.y + 4, end - x, gas.height - 8 }, left, fmaxf(1, floorf(APP.mono.scale)));
        if (room) KC_ScreenText(TextFormat("%ldK/%ldK", session->ctx_tokens / 1000, session->ctx_size / 1000), end + cw, gas.y + 2, gas.x + gas.width, KC_CRT_DIM);
    } else {
        KC_ScreenText("GAS ?", gas.x + cw, gas.y + 2, gas.x + gas.width, KC_CRT_DIM);
    }

    bool active = session->state == EKC_Ship_Working || session->state == EKC_Ship_Launching;
    bool embedded = KC_CockpitEmbeds(index, screen.width);
    cockpit->embedded = embedded;
    if (cockpit->talk && (embedded || session->state != EKC_Ship_Launching)) {
        cockpit->talk = false;
        if (embedded) cockpit->screen_focus = true;
        else GUI_SetFocus(cockpit->input);
    }
    // Its tasks, as its Claude Code reports them; a commander has none
    // Compact, the only place they are: more of the height
    float share = cockpit->art ? 0.25f : 0.4f;
    if (!session->commander) KC_CockpitTasks(index, embedded ? Clamp(floorf(screen.height * share / row), 3, cockpit->art ? 8 : 16)
                                                             : fmaxf(2, floorf(screen.height * (share + 0.05f) / row)));
    GUI_GridForXY(0, row, 0);
    // Not taken by Claude Code: back into the field, to send again or change
    if (session->outbox_state == EKC_Outbox_Failed && cockpit->input[0] == '\0') {
        snprintf(cockpit->input, sizeof(cockpit->input), "%s", session->outbox);
        KC_SessionOutboxClear(session);
    }
    if (embedded) {
        KC_CockpitTerminal(index);
        return;
    }
    // Activity
    Rectangle activity = GUI_GridNextY();
    DrawRectangleRec((Rectangle){ activity.x, activity.y, activity.width, 1 }, (Color){ 40, 70, 72, 255 });
    const char *spinner = "|/-\\";
    // Working with no event for a while: said, as it is (no progress made up)
    double quiet = session->last_event > 0 ? GetTime() - session->last_event : 0;
    char silence[48] = "";
    if (session->state == EKC_Ship_Working && quiet >= 60) snprintf(silence, sizeof(silence), "  [no news for %d min]", (int)(quiet / 60));
    KC_ScreenText(TextFormat("%c %s%s", active ? spinner[(int)(GetTime() * 3) % 4] : '*', session->activity[0] ? session->activity : "-", silence),
        activity.x, activity.y + 2, activity.x + activity.width, quiet >= 180 && silence[0] ? KC_CRT_WHITE : KC_CRT_TEAL);

    // The conversation: what is left above the authorization and the field
    bool permission = session->state == EKC_Ship_Permission;
    char probe[1][KC_PATH_MAX];
    bool with_images = KC_SessionImages(session, probe, 1) > 0;
    // The field: three lines of its font, less on a short monitor
    float input_h = fminf(3 * GUI_TextLineHeight(EGUI_Font_Default) + 12, fmaxf(row + 6, screen.height * 0.3f));
    float bottom = (permission ? row + 6 : 0) + (with_images ? row + 6 : 0) + input_h + 2;
    GUI_GridForXY(0, -row, bottom);
    Rectangle conversation = GUI_GridNextY();
    int columns = (int)((conversation.width - 2 * cw) / cw);
    int lines = 0;
    for (int m = 0; m < session->message_count; m++) lines += KC_ScreenWrap(session->messages[m].text, columns, NULL, NULL);
    // The instruction on its way, after the conversation, until Claude Code takes it
    const char *outbox_state = session->outbox_state == EKC_Outbox_Queued ? (session->claude_ready ? session->question ? "[waits: answer its question first]" : "[waits: Claude Code is busy with a dialog]" : "[waits for Claude Code to start]")
                             : session->outbox_state == EKC_Outbox_Empty || session->outbox_state == EKC_Outbox_Failed ? NULL : "[sending]";
    if (outbox_state != NULL) lines += KC_ScreenWrap(session->outbox, columns, NULL, NULL) + 1;
    int visible = (int)(conversation.height / APP.mono.ch);
    if (GUI_CheckCollisionCursorControlWin(conversation)) {
        GUI_CTX.temp->window_wheel_child = true;
        cockpit->scroll += GetMouseWheelMove() * 3;
    }
    cockpit->scroll = Clamp(cockpit->scroll, 0, fmaxf(0, (float)(lines - visible)));
    if (session->state == EKC_Ship_Launching && session->term >= 0) {
        // Until Claude Code reports (a question before it starts): its screen
        KC_TermTail(&APP.terms[session->term], conversation, KC_CRT_DIM);
    } else if (session->message_count == 0 && outbox_state == NULL) {
        KC_ScreenText("Type an instruction below and press Enter.", conversation.x, conversation.y, conversation.x + conversation.width, KC_CRT_DIM);
    } else {
        KC_ScreenWrapDraw draw = { conversation, conversation.y, lines - visible - (int)cockpit->scroll, KC_CRT_TEXT, NULL };
        if (draw.skip < 0) draw.skip = 0;
        for (int m = 0; m < session->message_count; m++) {
            draw.color  = session->messages[m].from_user ? KC_CRT_WHITE : KC_CRT_TEXT;
            draw.mark   = session->messages[m].from_user ? ">" : "C";
            KC_ScreenWrap(session->messages[m].text, columns, KC_ScreenWrapLine, &draw);
        }
        if (outbox_state != NULL) {
            draw.color  = KC_CRT_DIM;
            draw.mark   = ">";
            KC_ScreenWrap(session->outbox, columns, KC_ScreenWrapLine, &draw);
            KC_ScreenWrapLine(outbox_state, &draw);
        }
    }

    // A question of its, with its choices: answered in its screen, where
    // they are; Talk there only waits in the field until then
    if (permission && session->question) {
        GUI_GridForCols(6, row + 6);
        Rectangle what = GUI_GridNextXn(5);
        DrawRectangleRec(what, (Color){ 60, 22, 16, 255 });
        KC_ScreenText(TextFormat("ASKS: %s", session->permission), what.x + 4, what.y + 3, what.x + what.width - 4, KC_CRT_WHITE);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Orange), "Answer", NULL)) KC_SpaceSetScreen(index, 2);
    }
    // The authorization: ImKairos buttons answer Claude Code's prompt
    else if (permission) {
        GUI_GridForCols(6, row + 6);
        Rectangle what = GUI_GridNextXn(4);
        DrawRectangleRec(what, (Color){ 60, 22, 16, 255 });
        KC_ScreenText(TextFormat("ALLOW? %s", session->permission), what.x + 4, what.y + 3, what.x + what.width - 4, KC_CRT_WHITE);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Allow", NULL)) { KC_AppEnterSession(index); KC_AppAnswerPermission(true); }
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Deny", NULL))    { KC_AppEnterSession(index); KC_AppAnswerPermission(false); }
    }
    KC_ImagesRow(index);
    // The instruction field, in lines: Enter sends it to this ship's Claude
    // Code, Shift+Enter is a new line. While one is on its way, the button
    // says so; a click takes it back into the field.
    GUI_GridForCols(6, input_h);
    cockpit->input_rect = GUI_GridAt(0, 0);
    KC_KeyboardField(cockpit->input, cockpit->input_rect);
    bool typed_enter = GUI_IsFocused(cockpit->input) && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !KC_ShiftDown();
    // The text as it was before Enter put its new line in it (wherever the caret is)
    static char before[sizeof(((KC_Cockpit *)0)->input)];
    if (typed_enter) snprintf(before, sizeof(before), "%s", cockpit->input);
    GUI_Box input_box   = GUI_MakeBoxColor(GUI_GridNextXn(4), EGUI_ThemeColor_KairosEditor);
    input_box.opt.font  = EGUI_Font_Default;        // A text, not chrome: Unifont, as the editor
    GUI_Input(input_box, cockpit->input, cockpit->input, sizeof(cockpit->input), EGUI_Input_Multi);
    bool pending = session->outbox_state == EKC_Outbox_Queued || session->outbox_state == EKC_Outbox_Typed || session->outbox_state == EKC_Outbox_Sent;
    cockpit->talk_rect = GUI_GridNextX();
    KC_TalkButton(index, cockpit->talk_rect);
    cockpit->send_rect = GUI_GridNextX();
    bool send = GUI_Button(GUI_MakeBoxColor(cockpit->send_rect, pending ? EGUI_ThemeColor_Orange : EGUI_ThemeColor_Green), pending ? "Sending\n(take back)" : "Send", NULL);
    if (send && pending) {
        // Back into the field, before or after what is there
        char back[sizeof(cockpit->input)];
        snprintf(back, sizeof(back), "%s%s%s", session->outbox, cockpit->input[0] ? "\n" : "", cockpit->input);
        snprintf(cockpit->input, sizeof(cockpit->input), "%s", back);
        KC_SessionOutboxClear(session);
        GUI_SetFocus(cockpit->input);
    } else if (typed_enter || send) {
        // Enter has just put a new line in the field: it is not part of it
        if (typed_enter) snprintf(cockpit->input, sizeof(cockpit->input), "%s", before);
        // Not without what is being said
        if (KC_TalkState(index) != EKC_Voice_Idle) KC_AppStatus(true, "Still writing what you said");
        else if (cockpit->input[0] != '\0') {
            KC_AppEnterSession(index);
            // Kept in the field if it cannot go yet
            if (KC_SpaceSend(cockpit->input)) {
                cockpit->input[0]   = '\0';
                cockpit->scroll     = 0;
            }
        }
        GUI_SetFocus(cockpit->input);
    }
}

// The ship's progress, big: its percentage, how many tasks are OK (and
// failed), their blocks, then the tasks as they are now, as many as fit
static void KC_ProgressScreen(int index, Rectangle screen)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    KC_ScreenTitle(screen, "PROGRESS");
    Rectangle in    = { screen.x + 6, screen.y + APP.mono.ch + 6, screen.width - 12, screen.height - APP.mono.ch - 10 };
    int done, total, failed = 0, percent = KC_SessionPercent(session);
    KC_SessionProgress(session, &done, &total);
    for (int i = 0; i < session->task_count; i++) failed += !session->tasks[i].sub && session->tasks[i].state == EKC_Task_Failed;
    cockpit->progress_rect  = screen;
    cockpit->progress_done  = done;
    cockpit->progress_total = total;
    if (total == 0) {
        KC_ScreenCentered(session->commander ? "a commander has no tasks" : "no tasks reported yet", in, KC_CRT_DIM);
        cockpit->progress_scale = 0;
        return;
    }
    // The percentage as big as it fits: "100%" in half the width, a third of the height
    float base  = APP.mono.scale > 0 ? APP.mono.scale : 1, scale = base;
    for (int k = 2; k <= 8; k++)
        if (4 * APP.mono.cw / base * base * k <= in.width / 2 && APP.mono.ch / base * base * k <= in.height / 3) scale = base * k;
    KC_Mono big = APP.mono;
    KC_MonoSetScale(&big, scale);
    cockpit->progress_scale = scale / base;
    Color color = percent == 100 ? KC_CRT_GREEN : failed > 0 ? KC_CRT_RED : KC_CRT_WHITE;
    float x     = KC_MonoText(&big, TextFormat("%d%%", percent), in.x, in.y, in.x + in.width, color);
    // How many OK, half as big, beside it
    KC_Mono half = APP.mono;
    KC_MonoSetScale(&half, fmaxf(base, floorf(scale / base / 2) * base));
    float right = x + 2 * APP.mono.cw;
    KC_MonoText(&half, TextFormat("%d/%d OK", done, total), right, in.y, in.x + in.width, percent == 100 ? KC_CRT_GREEN : KC_CRT_TEXT);
    if (failed > 0) KC_MonoText(&half, TextFormat("%d FAILED", failed), right, in.y + half.ch, in.x + in.width, KC_CRT_RED);
    float y     = in.y + big.ch + 4;
    float size  = 6 * fmaxf(1, floorf(scale / 2));
    DrawRectangleRec((Rectangle){ in.x, y, in.width, size + 6 }, KC_BLOCK_PANEL);
    KC_TaskBlocks(session, (Rectangle){ in.x + 3, y + 3, in.width - 6, size }, size);
    y += size + 10;
    // The tasks, the one under way kept in sight
    float row   = half.ch + 2;
    int fit     = (int)((in.y + in.height - y) / row), active = 0, number = 0;
    for (int i = 0; i < session->task_count; i++)
        if (!session->tasks[i].sub && session->tasks[i].state == EKC_Task_Active) active = i;
    int skip    = 0;
    for (int i = 0, n = 0; i < active; i++) n += !session->tasks[i].sub, skip = n - fit + 2 > 0 ? n - fit + 2 : 0;
    for (int i = 0; i < session->task_count && fit > 0; i++) {
        const KC_Task *task = &session->tasks[i];
        if (task->sub || number++ < skip) continue;
        Color mark  = task->state == EKC_Task_Done ? KC_CRT_GREEN : task->state == EKC_Task_Failed ? KC_CRT_RED
                    : task->state == EKC_Task_Active ? KC_BLOCK_ACTIVE : KC_CRT_DIM;
        const char *sign = task->state == EKC_Task_Done ? "OK" : task->state == EKC_Task_Failed ? "!!" : task->state == EKC_Task_Active ? ">>" : "..";
        float at    = KC_MonoText(&half, sign, in.x, y, in.x + in.width, mark) + half.cw;
        KC_MonoText(&half, task->state == EKC_Task_Active && task->active[0] ? task->active : task->text, at, y, in.x + in.width,
            task->state == EKC_Task_Active ? KC_CRT_WHITE : task->state == EKC_Task_Pending ? KC_CRT_DIM : KC_CRT_TEXT);
        y += row;
        fit--;
    }
}

static KC_Terminal *KC_ShipCommandTerm(const KC_Session *session, EKC_Cmd command)
{
    uint64_t owner = KC_Hash(session->dir, strlen(session->dir));
    for (int slot = 0; slot < KC_MAX_TERMS; slot++)
        if (APP.term_used[slot] && APP.term_owner[slot] == owner && APP.term_command[slot] == (int)command) return &APP.terms[slot];
    return NULL;
}

static void KC_OutputScreen(int index, Rectangle screen)
{
    KC_ScreenTitle(screen, "RUN OUTPUT");
    float row = APP.mono.ch;
    Rectangle area = { screen.x + 4, screen.y + row + 4, screen.width - 8, screen.height - row - 6 };
    KC_Terminal *run = KC_ShipCommandTerm(&APP.sessions[index], EKC_Cmd_Run);
    const char *what = KC_CockpitItself(index) ? "BUILD AND RESTART: the IDE starts again with it"
                     : KC_AppShipRun(index) == EKC_ShipRun_Integrated ? "RUN starts the integrated version here" : "RUN starts the project here";
    if (run == NULL) KC_ScreenText(what, area.x, area.y, area.x + area.width, KC_CRT_DIM);
    else KC_TermTail(run, area, run->running ? KC_CRT_TEXT : KC_CRT_DIM);
}
// < MONITORS

// The button caps of the art, scaled into their sockets, their labels in
// the IDE's text; true when clicked
static bool KC_CockpitButton(Rectangle rect, int colorway, const char *label, bool lit)
{
    bool over       = GUI_CheckCollisionCursorControlWin(rect);
    bool pressed    = over && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    int state       = pressed ? 2 : (over || lit) ? 1 : 0;
    if (IsTextureValid(SPACE.buttons)) {
        Rectangle cell = { (float)colorway * KC_BUTTON_W, (float)state * KC_BUTTON_H, KC_BUTTON_W, KC_BUTTON_H };
        DrawTexturePro(SPACE.buttons, cell, rect, (Vector2){ 0, 0 }, 0, WHITE);
    } else {
        DrawRectangleRec(rect, state ? (Color){ 84, 90, 96, 255 } : (Color){ 60, 64, 68, 255 });
        DrawRectangleLinesEx(rect, 1, (Color){ 20, 22, 24, 255 });
    }
    Rectangle face = { rect.x, rect.y + (pressed ? 1 : 0), rect.width, rect.height * 0.9f };
    // A label wider than the button in two lines, its last word below
    const char *rest = strlen(label) * APP.mono.cw > face.width - 8 ? strrchr(label, ' ') : NULL;
    char first[32];
    snprintf(first, sizeof(first), "%.*s", (int)(rest != NULL ? rest - label : (long)strlen(label)), label);
    const char *lines[2] = { first, rest != NULL ? rest + 1 : "" };
    for (int i = 0; i < (rest != NULL ? 2 : 1); i++) {
        Rectangle line = { face.x, face.y + (rest != NULL ? (i - 0.5f) * APP.mono.ch : 0), face.width, face.height };
        KC_ScreenCentered(lines[i], (Rectangle){ line.x + 1, line.y + 1, line.width, line.height }, (Color){ 10, 10, 12, 220 });
        KC_ScreenCentered(lines[i], line, colorway == 0 ? KC_CRT_WHITE : (Color){ 250, 236, 210, 255 });
    }
    if (over) GUI_CTX.temp->cursor = EGUI_Cursor_Default;
    return over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

Rectangle KC_SpaceButtonRect(int index, EKC_Button button)
{
    return index >= 0 && index < KC_MAX_SESSIONS ? SPACE.cockpits[index].buttons[button] : (Rectangle){ 0 };
}

static EGUI_ThemeColor KC_ShipStateTheme(EKC_Ship state)
{
    switch (state) {
    case EKC_Ship_Working:      return EGUI_ThemeColor_Abstractica;
    case EKC_Ship_Permission:
    case EKC_Ship_Failed:       return EGUI_ThemeColor_Red;
    case EKC_Ship_Waiting:
    case EKC_Ship_Ready:        return EGUI_ThemeColor_Green;
    default:                    return EGUI_ThemeColor_Gray;
    }
}

// A cockpit's view: its art (when there is any) or the compact ImKairos
// cockpit; its View button switches between them
static bool KC_CockpitWantsArt(const GUI_Window *window, int index)
{
    return SPACE.loaded && window != NULL && SPACE.cockpits[index].show_art;
}

static void KC_CockpitNextMode(int index)
{
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    cockpit->show_art = !cockpit->show_art;
    KC_AppStatus(false, "%s: cockpit %s", APP.sessions[index].name, cockpit->show_art ? "Art" : "Compact");
}

// A compact cockpit, docked or in a window: only ImKairos controls on the
// grid, in the IDE's colors. The ship and its state, its buttons, and the
// main monitor's contents in all of the rest: its tasks are its progress.
static void KC_CockpitCompact(GUI_Window *window, int index)
{
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    Rectangle area      = window->workspace;
    KC_SCREEN           = KC_IDE_COLORS;
    // Narrow (a column of the desk): fewer columns of buttons
    bool narrow = area.width < 760;
    GUI_GridReset(area);
    GUI_GridForCols(narrow ? 4 : 8, KC_ROW_H);
    // The window's title has its name, the monitor its state: the branch, the view
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(narrow ? 2 : 6)), session->branch[0] ? session->branch : session->dir);
    KC_ScreenButton(index, GUI_GridNextX());
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), cockpit->show_art ? "View: Art" : "View: Compact", NULL)) KC_CockpitNextMode(index);
    // Its buttons, a row for each group
    EKC_Button buttons[KC_SOCKETS];
    int second;
    int count = KC_CockpitButtons(index, buttons, &second);
    static const EGUI_ThemeColor colors[EKC_Button_Count] = {
        EGUI_ThemeColor_Green, EGUI_ThemeColor_Green, EGUI_ThemeColor_Green, EGUI_ThemeColor_Red,
        EGUI_ThemeColor_Gray, EGUI_ThemeColor_Gray, EGUI_ThemeColor_Gray, EGUI_ThemeColor_Abstractica,
        EGUI_ThemeColor_Orange, EGUI_ThemeColor_Green, EGUI_ThemeColor_Gray, EGUI_ThemeColor_Gray, EGUI_ThemeColor_Gray,
    };
    static const char *labels[EKC_Button_Count] = { "Build", "Run", "Test", "Stop", "Code", "Diff", "Terminal", "Hangar", "Restart", "Integrate", "Rename", "Status", "Clean up" };
    for (int k = 0; k < count; k++) {
        EKC_Button b = buttons[k];
        if (k == 0 && second > 0) GUI_GridForCols(second, KC_ROW_H);
        if (k == second) GUI_GridForCols(count - second, KC_ROW_H);
        cockpit->buttons[b] = GUI_GridNextX();
        EGUI_ThemeColor color = b == EKC_Button_Integrate && !session->integrate ? EGUI_ThemeColor_Gray : colors[b];
        if (GUI_Button(GUI_MakeBoxColor(cockpit->buttons[b], color),
                KC_CockpitLabel(index, b, false) != NULL ? KC_CockpitLabel(index, b, false) : labels[b], NULL))
            KC_SpaceButton(index, b);
    }
    // The main monitor, all of the rest: its tasks are the progress (no
    // second monitor with them again)
    GUI_GridForXY(0, -120, 0);
    Rectangle body = GUI_GridNextY();
    SPACE.cockpits[index].progress_rect = (Rectangle){ 0 };
    KC_MainScreen(index, (Rectangle){ body.x, body.y + 2, body.width, body.height - 2 });
}

// A ship's cockpit window: maximized, the art scaled to fit (nearest-neighbor;
// whole factors when there is room for two, or always with whole_scale) and
// the monitors and buttons over it; docked or in a window, compact
void KC_CockpitContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    int index = KC_SHIP_OF_WIN(window->id);
    if (index < 0 || index >= APP.session_count) return;
    KC_Session *session = &APP.sessions[index];
    KC_Cockpit *cockpit = &SPACE.cockpits[index];
    window->title = session->name;
    Rectangle area = window->workspace;
    // The front cockpit is the selected ship: its worktree the open project
    // (when it comes to the front: a project opened from the menu stays until then)
    if (GUI_GetWindowZ(window->id) == 0 && SPACE.front_cockpit != window->id) {
        SPACE.front_cockpit = window->id;
        if (APP.session != index) KC_AppEnterSession(index);
    }
    bool with_art = KC_CockpitWantsArt(window, index);
    cockpit->art = with_art;
    memset(cockpit->buttons, 0, sizeof(cockpit->buttons));      // Not all of them are drawn every time
    if (!with_art) KC_CockpitCompact(window, index);
    float scale = fminf(area.width / KC_SPACE_W, area.height / KC_SPACE_H);
    if (scale >= 2 || (APP.settings.whole_scale && scale >= 1)) scale = floorf(scale);
    KC_SCREEN = KC_CRT_COLORS;
    Rectangle art = { floorf(area.x + (area.width - KC_SPACE_W * scale) / 2), floorf(area.y + (area.height - KC_SPACE_H * scale) / 2),
                      KC_SPACE_W * scale, KC_SPACE_H * scale };
    if (with_art) DrawRectangleRec(area, KC_HULL_COLOR);
    if (with_art && IsRenderTextureValid(cockpit->scene))
        DrawTexturePro(cockpit->scene.texture, (Rectangle){ 0, 0, KC_SPACE_W, -KC_SPACE_H }, art, (Vector2){ 0, 0 }, 0, WHITE);
    #define KC_ART(r) ((Rectangle){ art.x + (r).x * scale, art.y + (r).y * scale, (r).width * scale, (r).height * scale })

    if (with_art) {
        KC_MainScreen(index, KC_ART(SPACE.main_screen));
    if (SPACE.screen_count > 0) KC_ProgressScreen(index, KC_ART(SPACE.screens[0]));
    // The run's output in the last of the others (no more worktree nor systems)
    if (SPACE.screen_count > 1) KC_OutputScreen(index, KC_ART(SPACE.screens[SPACE.screen_count - 1]));
    // In the eight sockets: the first group from the left, the second
    // ending at the right
    EKC_Button buttons[KC_SOCKETS];
    int second;
    int count = KC_CockpitButtons(index, buttons, &second);
    for (int k = 0; k < count; k++) {
        EKC_Button b = buttons[k];
        int at = k < second ? k : KC_SOCKETS - (count - k);
        Rectangle socket = { SPACE.button_at[at].x, SPACE.button_at[at].y, KC_BUTTON_W, KC_BUTTON_H };
        cockpit->buttons[b] = KC_ART(socket);
        bool lit = false;
        if (b == EKC_Button_Build || b == EKC_Button_Run || b == EKC_Button_Test) {
            KC_Terminal *term = KC_ShipCommandTerm(session, b == EKC_Button_Build ? EKC_Cmd_Build : b == EKC_Button_Run ? EKC_Cmd_Run : EKC_Cmd_Test);
            lit = term != NULL && term->running;
        }
        // STOP lit while something it would stop runs
        for (int c = 0; b == EKC_Button_Stop && c < EKC_Cmd_Count && !lit; c++) {
            KC_Terminal *term = KC_ShipCommandTerm(session, (EKC_Cmd)c);
            lit = term != NULL && term->running;
        }
        const char *label = KC_CockpitLabel(index, b, true);
        if (label == NULL) label = KC_BUTTON_LABELS[b];
        int colorway = b == EKC_Button_Integrate && !session->integrate ? 0 : KC_BUTTON_COLORWAY[b];
        if (KC_CockpitButton(cockpit->buttons[b], colorway, label, lit || (b == EKC_Button_Integrate && session->integrate))) KC_SpaceButton(index, b);
    }
    }
    #undef KC_ART
    if (with_art) {
        Rectangle mode = { area.x + 6, area.y + 6, 120, KC_ROW_H };
        if (GUI_Button(GUI_MakeBox(mode), cockpit->show_art ? "View: Art" : "View: Compact", NULL)) KC_CockpitNextMode(index);
        mode.x += mode.width + 4;
        KC_ScreenButton(index, mode);
    }
    // Escape, while nothing in it has the keyboard, puts it away
    if (GUI_GetWindowZ(window->id) == 0 && GUI_CTX.temp->control_focus_ptr == NULL && IsKeyPressed(KEY_ESCAPE))
        KC_SpaceCloseCockpit(index);
    // The art fills the window: no scroll
    GUI_GridReset(area);
    GUI_GridForY(area.height);
    GUI_GridNextY();
}
// < COCKPIT WINDOWS

// > IMAGE WINDOW
// An image a ship names, fitted to the window: whole factors when it is
// smaller (pixel-exact), smooth when it is bigger; read again when the file
// changes (a screenshot taken again). < and > go through the ship's images.
static void KC_ImageLoad(void)
{
    const char *path = SPACE.image_paths[SPACE.image_index];
    struct stat info;
    long mtime = stat(path, &info) == 0 ? (long)info.st_mtime * 1000 + info.st_mtim.tv_nsec / 1000000 : -1;
    if (strcmp(SPACE.image_loaded, path) == 0 && mtime == SPACE.image_mtime) return;
    if (IsTextureValid(SPACE.image)) UnloadTexture(SPACE.image);
    SPACE.image = LoadTexture(path);
    SPACE.image_mtime = mtime;
    snprintf(SPACE.image_loaded, sizeof(SPACE.image_loaded), "%s", path);
}

static void KC_ImageShow(void)
{
    KC_ImageLoad();
    if (GUI_GetWindow(KC_IMAGE_ID) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_IMAGE_ID, KC_ImageContents);
        opt.title           = "Image";
        opt.colors          = KC_LOOK_TITLE_DARK;
        opt.shape           = (Rectangle){ GetScreenWidth() * 0.15f, GetScreenHeight() * 0.1f, GetScreenWidth() * 0.6f, GetScreenHeight() * 0.75f };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_IMAGE_ID);
    GUI_RaiseWindow(KC_IMAGE_ID);
}

void KC_SpaceOpenImage(int session, int index)
{
    if (session < 0 || session >= APP.session_count) return;
    SPACE.image_count = KC_SessionImages(&APP.sessions[session], SPACE.image_paths, 16);
    if (index < 0 || index >= SPACE.image_count) return;
    SPACE.image_index = index;
    KC_ImageShow();
}

// An image file of the project (the Project window), alone
void KC_SpaceOpenImagePath(const char *path)
{
    snprintf(SPACE.image_paths[0], KC_PATH_MAX, "%s", path);
    SPACE.image_count = 1;
    SPACE.image_index = 0;
    KC_ImageShow();
}

void KC_ImageContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    static char title[KC_PATH_MAX + 16];
    Rectangle area = window->workspace;
    if (SPACE.image_count == 0) return;
    if (GetTime() > SPACE.image_checked + 1) { SPACE.image_checked = GetTime(); KC_ImageLoad(); }
    const char *path = SPACE.image_paths[SPACE.image_index];
    snprintf(title, sizeof(title), "Image: %s", KC_Basename(path));
    window->title = title;
    GUI_GridReset(area);
    GUI_GridForCols(8, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "< Older", NULL) && SPACE.image_index + 1 < SPACE.image_count) { SPACE.image_index++; KC_ImageLoad(); }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Newer >", NULL) && SPACE.image_index > 0) { SPACE.image_index--; KC_ImageLoad(); }
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(6)), IsTextureValid(SPACE.image)
        ? TextFormat("%d/%d  %dx%d  %s", SPACE.image_index + 1, SPACE.image_count, SPACE.image.width, SPACE.image.height, path)
        : TextFormat("Cannot read %s", path));
    GUI_GridForXY(0, -1, 0);
    Rectangle view = GUI_GridNextY();
    DrawRectangleRec(view, BLACK);
    if (IsTextureValid(SPACE.image)) {
        float scale = fminf(view.width / SPACE.image.width, view.height / SPACE.image.height);
        if (scale >= 1) scale = floorf(scale);
        SetTextureFilter(SPACE.image, scale >= 1 ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
        Rectangle dest = { floorf(view.x + (view.width - SPACE.image.width * scale) / 2), floorf(view.y + (view.height - SPACE.image.height * scale) / 2),
                           SPACE.image.width * scale, SPACE.image.height * scale };
        DrawTexturePro(SPACE.image, (Rectangle){ 0, 0, (float)SPACE.image.width, (float)SPACE.image.height }, dest, (Vector2){ 0, 0 }, 0, WHITE);
    }
    GUI_GridReset(area);
    GUI_GridForY(area.height);
    GUI_GridNextY();
}
// < IMAGE WINDOW

// > NEW SHIP
void KC_SpaceOpenNewShip(const char *repo)
{
    if (repo != NULL) snprintf(SPACE.new_repo, sizeof(SPACE.new_repo), "%s", repo);
    else if (SPACE.new_repo[0] == '\0' && APP.history.last[0] != '\0') snprintf(SPACE.new_repo, sizeof(SPACE.new_repo), "%s", APP.history.last);
    GUI_Window *window = GUI_GetWindow(KC_NEW_SHIP_ID);
    if (window == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_NEW_SHIP_ID, KC_NewShipContents);
        opt.title           = "New ship";
        opt.colors          = KC_LOOK_TITLE_LIGHT;
        opt.focused_face    = true;
        float width = fminf(760, GetScreenWidth() - 40.0f), height = fminf(520, GetScreenHeight() - 80.0f);
        opt.shape           = (Rectangle){ (GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2, width, height };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_NEW_SHIP_ID);
    GUI_RaiseWindow(KC_NEW_SHIP_ID);
    GUI_SetFocus(SPACE.new_prompt);
    SPACE.new_opened = true;
}

// Dictation: the music waits while the microphone listens
void KC_NewShipContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "A ship is a Claude Code session in its own git worktree of the project.");
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Project");
    Rectangle field = GUI_GridNextXn(4);
    KC_KeyboardField(SPACE.new_repo, field);
    GUI_Input(GUI_MakeBox(field), SPACE.new_repo, SPACE.new_repo, sizeof(SPACE.new_repo), EGUI_Input_Text);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Browse...", NULL)) {
        if (SPACE.new_repo[0] != '\0' && DirectoryExists(SPACE.new_repo)) snprintf(APP.browse_dir, sizeof(APP.browse_dir), "%s", SPACE.new_repo);
        KC_DeskOpenLauncher(true);
    }
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Name (auto)");
    field = GUI_GridNextXn(5);
    KC_KeyboardField(SPACE.new_name, field);
    GUI_Input(GUI_MakeBox(field), SPACE.new_name, SPACE.new_name, sizeof(SPACE.new_name), EGUI_Input_Text);
    GUI_GridForCols(6, KC_ROW_H);
    // The first prompt for Claude Code, in lines: Enter launches, Shift+Enter is a new line
    GUI_GridForCols(6, KC_ROW_H * 6);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Prompt");
    field = GUI_GridNextXn(5);
    KC_KeyboardField(SPACE.new_prompt, field);
    GUI_Box prompt_box  = GUI_MakeBox(field);
    prompt_box.opt.font = EGUI_Font_Default;        // Unifont, as the cockpit's field
    bool in_lines = GUI_IsFocused(SPACE.new_prompt);
    bool enter = (in_lines || GUI_IsFocused(SPACE.new_name) || GUI_IsFocused(SPACE.new_repo))
              && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !(in_lines && KC_ShiftDown());
    // The text and its caret as they were before Enter put its new line in
    // it: that is not part of the prompt, nor stays if it cannot launch
    static char before[sizeof(SPACE.new_prompt)];
    GUI_FocusStatus caret = GUI_CTX.temp->focus_status;
    bool restore = enter && in_lines;
    if (restore) snprintf(before, sizeof(before), "%s", SPACE.new_prompt);
    GUI_Input(prompt_box, SPACE.new_prompt, SPACE.new_prompt, sizeof(SPACE.new_prompt), EGUI_Input_Multi);
    if (restore) {
        snprintf(SPACE.new_prompt, sizeof(SPACE.new_prompt), "%s", before);
        GUI_CTX.temp->focus_status = caret;
    }
    if (SPACE.new_opened) enter = SPACE.new_opened = false;
    GUI_GridForCols(7, KC_ROW_H);
    // Talk: the prompt said aloud, written at its end
    EKC_Voice voice = KC_TalkState(KC_TALK_NEW_SHIP);
    SPACE.talk_rect = GUI_GridNextX();
    KC_TalkButton(KC_TALK_NEW_SHIP, SPACE.talk_rect);
    bool failed     = SPACE.voice_ship == KC_TALK_NEW_SHIP && SPACE.voice.error[0] != '\0';
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(3)), voice == EKC_Voice_Recording ? (KC_SpaceVoiceDeaf() ? "Not heard: speak nearer" : "Listening") : voice != EKC_Voice_Idle ? "Writing what you said"
        : failed ? SPACE.voice.error : "Enter: launch   Shift+Enter: new line");
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL)) GUI_MinimizeWindow(KC_NEW_SHIP_ID);
    // As a commander: it watches over the other ships, with this prompt or a report first
    bool commander = GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Orange), "Commander", NULL);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Launch", NULL) || enter || commander) {
        // Not without what is being said
        if (voice != EKC_Voice_Idle) KC_AppStatus(true, "Still writing what you said");
        else if ((commander ? KC_AppNewCommander : KC_AppNewSession)(SPACE.new_repo, SPACE.new_name, SPACE.new_prompt)) {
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

// < NEW SHIP

// > RENAME
void KC_SpaceOpenRename(int index)
{
    if (index < 0 || index >= APP.session_count) return;
    snprintf(SPACE.rename_id, sizeof(SPACE.rename_id), "%s", APP.sessions[index].id);
    snprintf(SPACE.rename_text, sizeof(SPACE.rename_text), "%s", APP.sessions[index].name);
    if (GUI_GetWindow(KC_RENAME_ID) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_RENAME_ID, KC_RenameContents);
        opt.title           = "Rename ship";
        opt.colors          = KC_LOOK_TITLE_LIGHT;
        opt.focused_face    = true;
        float width = fminf(460, GetScreenWidth() - 40.0f), height = 150;
        opt.shape           = (Rectangle){ (GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2, width, height };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_RENAME_ID);
    GUI_RaiseWindow(KC_RENAME_ID);
    GUI_SetFocus(SPACE.rename_text);
    SPACE.rename_opened = true;
}

void KC_RenameContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    int index = -1;
    for (int i = 0; i < APP.session_count; i++)
        if (strcmp(APP.sessions[i].id, SPACE.rename_id) == 0) index = i;
    if (index < 0) { GUI_MinimizeWindow(KC_RENAME_ID); return; }
    bool focused = GUI_IsFocused(SPACE.rename_text);
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("New name of %s:", APP.sessions[index].name));
    Rectangle field = GUI_GridNextY();
    KC_KeyboardField(SPACE.rename_text, field);
    GUI_Input(GUI_MakeBox(field), SPACE.rename_text, SPACE.rename_text, sizeof(SPACE.rename_text), EGUI_Input_Text);
    // All of it selected: what is written replaces it
    if (SPACE.rename_opened && GUI_IsFocused(SPACE.rename_text)) {
        GUI_CTX.temp->focus_status.select_anchor = 0;
        GUI_CTX.temp->focus_status.blink_cursor  = (int)strlen(SPACE.rename_text);
        SPACE.rename_opened = false;
    }
    GUI_GridForCols(2, KC_ROW_H);
    bool cancel = GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL) || (focused && IsKeyPressed(KEY_ESCAPE));
    SPACE.rename_ok = GUI_GridNextX();
    bool rename = GUI_Button(GUI_MakeBoxColor(SPACE.rename_ok, EGUI_ThemeColor_Green), "Rename", NULL)
               || (focused && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)));
    // A name it cannot have: the dialog stays, the status says why
    if (cancel || (rename && KC_AppRenameSession(index, SPACE.rename_text))) {
        GUI_SetFocus(NULL);
        GUI_MinimizeWindow(KC_RENAME_ID);
    }
}
// < RENAME

// > ORBITAL
// The orbit is an ImKairos window (KC_ORBIT_ID), docked at the top of the
// right column: its own pixel canvas (the ships' panels), drawn before the windows and shown in
// it at a whole factor, with ImKairos buttons over it.
#define KC_ORBIT_MIN_W  480         // Logical pixels from which it doubles

void KC_SpaceOpenOrbit(void)
{
    if (GUI_GetWindow(KC_ORBIT_ID) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_ORBIT_ID, KC_OrbitContents);
        opt.title           = "Orbit";
        opt.colors          = KC_LOOK_WINDOWS;
        opt.focused_face    = false;
        opt.shape           = (Rectangle){ GetScreenWidth() - 520.0f, 40, 500, 460 };
        // Part of the desk: no title bar, it is not closed nor moved
        opt.no_title = opt.no_close = opt.no_menu = opt.no_move = opt.no_resize = true;
        GUI_OpenWindowOpt(opt);
        GUI_DockWindow(KC_ORBIT_ID, KC_SLOT_ORBIT);
    }
    GUI_RestoreWindow(KC_ORBIT_ID);
}

// No window in sight takes the keys: none, or the orbit in front
static bool KC_OrbitHasKeys(void)
{
    if (GUI_CTX.temp->control_focus_ptr != NULL) return false;
    GUI_Window *front = GUI_GetWindowByZindex(0);
    return front == NULL || front->minimized || front->id == KC_ORBIT_ID;
}

// The orbit's canvas: the fleet and what is left of the plan, a panel per
// ship, the last message or what the blocks mean
static void KC_OrbitalView(void)
{
    KC_SCREEN = KC_CRT_COLORS;
    KC_SpaceBackground();
    Rectangle lanes = KC_LanesArea();
    if (SPACE.mouse_free && GetMouseWheelMove() != 0) {
        SPACE.orbit_scroll -= GetMouseWheelMove() * KC_LaneHeight();
        KC_ShipsUpdate(0);
    }
    SPACE.hovered_ship = -1;
    for (int i = 0; i < APP.session_count; i++)
        if (SPACE.lane_of[i] >= 0 && SPACE.mouse_free && CheckCollisionPointRec(SPACE.mouse, lanes) && CheckCollisionPointRec(SPACE.mouse, KC_LaneRect(i)))
            SPACE.hovered_ship = i;
    BeginScissorMode((int)lanes.x, (int)lanes.y, (int)lanes.width, (int)lanes.height);
        for (int i = 0; i < APP.session_count; i++)
            if (SPACE.lane_of[i] >= 0) KC_ShipDraw(i, i == SPACE.hovered_ship);
    EndScissorMode();
    float content = SPACE.lane_units * KC_LaneHeight();
    if (content > lanes.height)     // More than fit: where they are
        DrawRectangleRec((Rectangle){ SPACE.width - 2.0f, lanes.y + lanes.height * SPACE.orbit_scroll / content, 2, lanes.height * lanes.height / content }, KC_CRT_TEXT);
    if (APP.session_count == 0) KC_PixCentered("NO SHIPS: LAUNCH ONE WITH NEW SHIP", lanes, KC_CRT_TEXT);
    else if (SPACE.lane_count == 0) KC_PixCentered("EVERY SHIP IS IN THE HANGAR", lanes, KC_CRT_TEXT);

    // The fleet, then the plan, at the top
    int waiting = 0, working = 0;
    for (int i = 0; i < APP.session_count; i++) {
        waiting += SPACE.lane_of[i] >= 0 && KC_SessionWaitsForUser(&APP.sessions[i]);
        working += APP.sessions[i].state == EKC_Ship_Working;
    }
    float used = KC_PixText(TextFormat("SHIPS %d  WORKING %d", SPACE.lane_count, working), 6, 4, 0, KC_CRT_TEXT);
    const char *wait = TextFormat("WAITING FOR YOU %d", waiting);
    if (waiting > 0 && used + KC_PixWidth(wait) + 24 > SPACE.width) wait = TextFormat("WAITING %d", waiting);
    if (waiting > 0) KC_PixText(wait, SPACE.width - KC_PixWidth(wait) - 6, 4, 0, fmod(GetTime(), 1.0) < 0.5 ? KC_CRT_WHITE : KC_CRT_RED);
    const KC_Session *plan = KC_PlanSource();
    float half = floorf((SPACE.width - 12 - 10) / 2.0f);
    KC_PlanGauge("5H", plan != NULL ? &plan->limit_hours : NULL, 6, 4 + (float)KC_PIX_LINE, half);
    KC_PlanGauge("WEEK", plan != NULL ? &plan->limit_week : NULL, 6 + half + 10, 4 + (float)KC_PIX_LINE, half);

    float bottom = SPACE.height - KC_PIX_LINE - 1, x = 6;
    if (APP.status[0] != '\0' && GetTime() - APP.status_time < 8) {
        KC_PixText(APP.status, 6, bottom, SPACE.width - 12, APP.status_error ? KC_CRT_RED : KC_CRT_DIM);
    } else {
        static const struct { EKC_Block block; const char *name; } legend[] = {
            { EKC_Block_Done, "OK" }, { EKC_Block_Active, "IN PROGRESS" }, { EKC_Block_Failed, "FAILED" }, { EKC_Block_Pending, "PENDING" },
        };
        for (int i = 0; i < 4; i++) {
            KC_BlockDraw(x, bottom + 2, 6, legend[i].block, legend[i].block == EKC_Block_Active, false);
            x += 10 + KC_PixText(legend[i].name, x + 10, bottom, 0, KC_CRT_DIM) + 10;
        }
    }
    if (SPACE.hovered_ship >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) SPACE.open_request = SPACE.hovered_ship;
}

// The hangar: the plan in detail, then every ship in a row with Open, those in
// the orbit first, then those in the hangar as they got there, the last
// first, under TODAY, YESTERDAY and OLDER; all of it scrolled under the orbit's buttons; its cockpit
// has Hangar and Launch. A ship goes to the hangar (out of the orbit, its
// cockpit put away, its session as it was) and back.
bool KC_SpaceSetHangar(int index, bool hangar)
{
    if (index < 0 || index >= APP.session_count) return false;
    KC_Session *session = &APP.sessions[index];
    if (!hangar && session->hangar && KC_AppInOrbit() >= KC_MAX_ORBIT) {
        KC_AppStatus(true, "%d ships in orbit already: send one to the hangar first", KC_MAX_ORBIT);
        return false;
    }
    if (hangar && !session->hangar) session->hangar_at = (long)time(NULL);
    session->hangar = hangar;
    session->dirty  = true;
    if (hangar) KC_SpaceCloseCockpit(index);
    KC_AppStatus(false, hangar ? "%s: in the hangar" : "%s: back in orbit", session->name);
    return true;
}

bool KC_SpaceSend(const char *text)
{
    if (!KC_AppRelieveCommander(APP.session, text)) return KC_AppSendToClaude(text);
    SPACE.open_request = APP.session_count - 1;
    SPACE.cockpits[SPACE.open_request].talk = true;
    return true;
}

// Its project: the selected ship's, New ship's, or the last one
void KC_SpaceTalkCommander(const char *instruction)
{
    int index = KC_AppCommander();
    bool launch = index < 0;
    if (index < 0) {
        const KC_Session *selected = KC_AppSession();
        const char *repo = selected != NULL ? selected->repo : SPACE.new_repo[0] != '\0' ? SPACE.new_repo : APP.history.last;
        if (repo[0] == '\0') { KC_SpaceOpenNewShip(NULL); return; }
        if (!KC_AppNewCommander(repo, "", instruction != NULL ? instruction : "")) return;
        index = APP.session_count - 1;
    }
    else if (instruction != NULL && KC_AppRelieveCommander(index, instruction)) {
        launch = true;
        index  = APP.session_count - 1;
    }
    KC_SpaceOpenCockpit(index);
    SPACE.cockpits[index].talk = true;
    if (instruction != NULL && !launch) KC_AppSendToClaude(instruction);      // The cockpit opened: it is the selected ship
}

// Text of the IDE's, in a cell of a window's grid, cut by its workspace
static void KC_CellTextColor(Rectangle cell, const char *text, Color color)
{
    GUI_BeginControlScissor();
        KC_ScreenText(text, cell.x + 2, floorf(cell.y + (cell.height - APP.mono.ch) / 2), cell.x + cell.width - 2, color);
    EndScissorMode();
}

static void KC_CellText(Rectangle cell, const char *text, EGUI_ThemeColor theme)
{
    KC_CellTextColor(cell, text, GUI_GetThemeColors(KC_TextTheme(GUI_GetThemeColor(), theme)).tx_color_0);
}

// A limit of the plan: its bar and what is left, then when it starts again
static void KC_PlanRow(const char *name, const KC_Limit *limit)
{
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    GUI_GridForCols(4, KC_ROW_H);
    KC_CellText(GUI_GridNextX(), name, plain);
    Rectangle bar = GUI_GridNextXn(2), left = GUI_GridNextX();
    if (!limit->known) { KC_CellText(bar, "not told", plain); return; }
    bool over = KC_LimitOver(limit);
    GUI_BeginControlScissor();
        KC_LeftBar((Rectangle){ bar.x, bar.y + 6, bar.width - 4, bar.height - 12 }, KC_LimitLeft(limit), 2);
    EndScissorMode();
    KC_CellText(left, TextFormat("%d%% left", (int)KC_LimitLeft(limit)), KC_LimitLeft(limit) <= 15 ? EGUI_ThemeColor_Red : plain);
    char when[32] = "";
    time_t resets = (time_t)limit->resets;
    strftime(when, sizeof(when), "%a %d, %H:%M", localtime(&resets));
    GUI_GridForXY(0, KC_ROW_H, 0);
    KC_CellText(GUI_GridNextY(), limit->resets <= 0 ? TextFormat("%d%% used", (int)limit->used)
        : over ? TextFormat("started again %s; no news since", when)
        : TextFormat("%d%% used; resets %s (%s)", (int)limit->used, when, KC_TimeLeft(limit->resets - (long)time(NULL))), plain);
}

// A row: its name, its state, its tasks, its gas, Open
#define KC_HANGAR_COLS      12

static void KC_HangarRow(int index)
{
    KC_Session *session = &APP.sessions[index];
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
    // Scrolled out of sight: only its place
    if (!CheckCollisionRecs(GUI_GridAt(0, 0), SPACE.hangar_rect)) {
        SPACE.open_rect[index] = (Rectangle){ 0 };
        GUI_GridNextXn(KC_HANGAR_COLS);
        return;
    }
    KC_CellText(GUI_GridNextXn(4), session->name, session->commander ? EGUI_ThemeColor_Orange : plain);
    KC_CellTextColor(GUI_GridNextXn(3), KC_ShipStateName(session->state), KC_HANGAR_STATES[session->state < EKC_Ship_Count ? session->state : 0]);
    int percent = KC_SessionPercent(session);
    float left = 100 - session->ctx_percent;
    Rectangle tasks = GUI_GridNextX(), gas = GUI_GridNextXn(2);
    tasks.width += gas.width / 4; gas.x += gas.width / 4; gas.width *= 0.75f;
    KC_CellText(tasks, percent >= 0 ? TextFormat("%d%%", percent) : "--", plain);
    KC_CellText(gas, session->ctx_known ? TextFormat("%d%%", (int)left) : "?", session->ctx_known && left <= 15 ? EGUI_ThemeColor_Red : plain);
    Rectangle open = GUI_GridNextXn(2);
    SPACE.open_rect[index] = open;
    if (GUI_Button(GUI_MakeBox(open), "Open", NULL)) KC_SpaceOpenCockpit(index);
}

// What every ship has used in all, the one that cost most first
static int KC_StatsOrder(const void *a, const void *b)
{
    const KC_Session *first = &APP.sessions[*(const int *)a], *second = &APP.sessions[*(const int *)b];
    double more = KC_SessionCost(second) - KC_SessionCost(first);
    if (more != 0) return more > 0 ? 1 : -1;
    return (second->usage.out > first->usage.out) - (second->usage.out < first->usage.out);
}

static const char *KC_StatsTokens(long tokens)
{
    return tokens >= 1000000 ? TextFormat("%.1fM", tokens / 1e6) : tokens >= 1000 ? TextFormat("%ldK", tokens / 1000) : TextFormat("%ld", tokens);
}

static void KC_StatsRow(const char *name, EGUI_ThemeColor theme, double cost, const KC_Usage *usage)
{
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
    KC_CellText(GUI_GridNextXn(4), name, theme);
    KC_CellText(GUI_GridNextXn(2), cost > 0 ? TextFormat("$%.2f", cost) : "?", plain);
    KC_CellText(GUI_GridNextXn(2), KC_StatsTokens(usage->out), plain);
    KC_CellText(GUI_GridNextXn(2), KC_StatsTokens(usage->fresh), plain);
    KC_CellText(GUI_GridNextXn(2), KC_StatsTokens(usage->cached), plain);
}

static void KC_StatsRows(void)
{
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    // Transcripts not read yet (the first time): some of them each frame
    double until = GetTime() + 0.004;
    for (int i = 0; i < APP.session_count && GetTime() < until; i++)
        while (KC_SessionReadUsage(&APP.sessions[i]) && GetTime() < until) { }
    int order[KC_MAX_SESSIONS];
    KC_Usage all = { 0 };
    double cost = 0;
    for (int i = 0; i < APP.session_count; i++) {
        const KC_Usage *usage = &APP.sessions[i].usage;
        order[i]    = i;
        cost       += KC_SessionCost(&APP.sessions[i]);
        all.fresh  += usage->fresh;
        all.cached += usage->cached;
        all.out    += usage->out;
    }
    qsort(order, (size_t)APP.session_count, sizeof(order[0]), KC_StatsOrder);
    GUI_GridForXY(0, KC_ROW_H, 0);
    KC_CellText(GUI_GridNextY(), "COST at API prices (a plan bills none)", plain);
    GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
    KC_CellText(GUI_GridNextXn(4), "SHIP", plain);
    KC_CellText(GUI_GridNextXn(2), "COST", plain);
    KC_CellText(GUI_GridNextXn(2), "OUT", plain);
    KC_CellText(GUI_GridNextXn(2), "IN", plain);
    KC_CellText(GUI_GridNextXn(2), "CACHED", plain);
    KC_StatsRow(TextFormat("All: %d", APP.session_count), plain, cost, &all);
    for (int i = 0; i < APP.session_count; i++) {
        const KC_Session *session = &APP.sessions[order[i]];
        KC_StatsRow(session->name, session->commander ? EGUI_ThemeColor_Orange : plain, KC_SessionCost(session), &session->usage);
    }
}

// The ships in the hangar, the last to get there first (those of before it
// was kept last, the newest of them first)
static int KC_HangarOrder(const void *a, const void *b)
{
    int first = *(const int *)a, second = *(const int *)b;
    long at = APP.sessions[first].hangar_at, other = APP.sessions[second].hangar_at;
    if (at != other) return at < other ? 1 : -1;
    return second - first;
}

// 0 today, 1 yesterday, 2 before (or not known), by the local calendar
static int KC_HangarDay(long at)
{
    time_t now = time(NULL);
    struct tm day = *localtime(&now);
    day.tm_hour = day.tm_min = day.tm_sec = 0;
    day.tm_isdst = -1;
    time_t today = mktime(&day);
    day.tm_mday -= 1;
    day.tm_isdst = -1;
    time_t yesterday = mktime(&day);
    return at >= (long)today ? 0 : at >= (long)yesterday ? 1 : 2;
}

static void KC_HangarRows(void)
{
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    const KC_Session *plan = KC_PlanSource();
    if (plan == NULL) {
        GUI_GridForXY(0, KC_ROW_H, 0);
        KC_CellText(GUI_GridNextY(), "Plan: no Claude Code has told its limits yet", plain);
    } else {
        KC_PlanRow("5 hours", &plan->limit_hours);
        KC_PlanRow("Week", &plan->limit_week);
        char when[32] = "?";
        time_t told = (time_t)(plan->limits_at / 1000);
        if (told > 0) strftime(when, sizeof(when), "%a %d, %H:%M", localtime(&told));
        GUI_GridForXY(0, KC_ROW_H, 0);
        KC_CellText(GUI_GridNextY(), TextFormat("Told %s by %s%s%s", when, plan->name, plan->model[0] ? ", " : "", plan->model), plain);
    }
    GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
    KC_CellTextColor(GUI_GridNextXn(4), "SHIP", KC_HANGAR_HEAD);
    KC_CellTextColor(GUI_GridNextXn(3), "STATE", KC_HANGAR_HEAD);
    Rectangle tasks = GUI_GridNextX(), gas = GUI_GridNextXn(4);
    tasks.width += gas.width / 8;
    gas.x += gas.width / 8;
    KC_CellTextColor(tasks, "DONE", KC_HANGAR_HEAD);
    KC_CellTextColor(gas, "GAS", KC_HANGAR_HEAD);
    int order[KC_MAX_SESSIONS], in_hangar = 0;
    for (int i = 0; i < APP.session_count; i++)
        if (!APP.sessions[i].hangar) KC_HangarRow(i);
        else order[in_hangar++] = i;
    if (in_hangar == 0) return;
    GUI_GridForXY(0, KC_ROW_H, 0);
    KC_CellText(GUI_GridNextY(), TextFormat("In the hangar: %d", in_hangar), plain);
    qsort(order, (size_t)in_hangar, sizeof(order[0]), KC_HangarOrder);
    int group = -1;
    for (int i = 0; i < in_hangar; i++) {
        int day = KC_HangarDay(APP.sessions[order[i]].hangar_at);
        if (day != group) {
            static const char *names[] = { "TODAY", "YESTERDAY", "OLDER" };
            group = day;
            GUI_GridForXY(0, KC_ROW_H, 0);
            KC_CellTextColor(GUI_GridNextY(), names[day], KC_HANGAR_DAY);
        }
        KC_HangarRow(order[i]);
    }
}

// The rows in `view`, with a scroll of their own: what is above stays. While
// they are drawn the window's workspace is the view, which cuts them and the
// clicks on them.
static void KC_HangarList(GUI_Window *window, Rectangle view, void (*draw)(void))
{
    Rectangle workspace = window->workspace;
    Rectangle rows      = { view.x, view.y, view.width - KC_SCROLLBAR_W - 2, view.height };
    float most          = fmaxf(0, SPACE.hangar_height - view.height);
    if (GUI_CheckCollisionCursorControlWin(view)) {
        GUI_CTX.temp->window_wheel_child = true;
        SPACE.hangar_scroll -= GetMouseWheelMove() * KC_ROW_H * 2;
    }
    SPACE.hangar_scroll = Clamp(SPACE.hangar_scroll, 0, most);
    SPACE.hangar_rect   = view;
    window->workspace   = rows;
    GUI_GridReset(rows);
    GUI_CTX.temp->grid.current_scroll = -SPACE.hangar_scroll;
    draw();
    GUI_GridAutoJump();
    SPACE.hangar_height = GUI_CTX.temp->grid.used_height;
    window->workspace   = workspace;
    if (SPACE.hangar_height > view.height)
        KC_DrawScrollbar((Rectangle){ view.x + view.width - KC_SCROLLBAR_W, view.y, KC_SCROLLBAR_W, view.height },
            SPACE.hangar_scroll, SPACE.hangar_height, view.height, true);
}

// The orbit window: the fleet and its commands on a row of ImKairos
// controls, the canvas under them at the biggest whole factor that keeps
// it KC_ORBIT_MIN_W wide
// > TASKS TAB
// The project's backlog: a field to keep a task, each with Launch (a new ship
// with it), Up and Edit (back into the field); Auto sends the next to a free
// ship while the plan has room
const char *KC_BacklogRepo(void)
{
    if (SPACE.backlog_repo[0] != '\0') return SPACE.backlog_repo;
    KC_Session *selected = KC_AppSession();
    return selected != NULL ? selected->repo : APP.history.last;
}

// The next of the recent projects
static void KC_BacklogNextProject(void)
{
    const char *repo = KC_BacklogRepo();
    int at = -1;
    for (int i = 0; i < APP.history.count; i++)
        if (strcmp(APP.history.items[i].path, repo) == 0) at = i;
    if (APP.history.count > 0)
        snprintf(SPACE.backlog_repo, sizeof(SPACE.backlog_repo), "%s", APP.history.items[(at + 1) % APP.history.count].path);
}

static void KC_BacklogKeep(void)
{
    if (KC_AppBacklogAdd(KC_BacklogRepo(), SPACE.backlog_input)) SPACE.backlog_input[0] = '\0';
}

// Its first line, and that there is more
static const char *KC_BacklogLine(const char *text)
{
    static char line[200];
    size_t length = strcspn(text, "\n");
    snprintf(line, sizeof(line), "%.*s%s", (int)(length < 180 ? length : 180), text, text[length] != '\0' || length >= 180 ? " ..." : "");
    return line;
}

static void KC_BacklogTop(void)
{
    const char *repo            = KC_BacklogRepo();
    KC_BacklogProject *project  = KC_BacklogProjectOf(&APP.backlog, repo, false);
    GUI_GridForCols(4, KC_ROW_H);
    SPACE.backlog_project_rect = GUI_GridNextXn(3);
    if (GUI_Button(GUI_MakeBox(SPACE.backlog_project_rect), repo[0] ? TextFormat("Project: %s", KC_Basename(repo)) : "Project: none yet", NULL))
        KC_BacklogNextProject();
    bool manual = project != NULL && project->manual;
    SPACE.backlog_auto_rect = GUI_GridNextX();
    if (GUI_Button(GUI_MakeBoxColor(SPACE.backlog_auto_rect, manual ? EGUI_ThemeColor_Gray : EGUI_ThemeColor_Green), manual ? "Auto: off" : "Auto: on", NULL)
        && (project = KC_BacklogProjectOf(&APP.backlog, repo, true)) != NULL) {
        project->manual = !manual;
        KC_BacklogSave(&APP.backlog);
    }
    // The field, in lines: Enter keeps it, Shift+Enter is a new line
    GUI_GridForCols(5, KC_ROW_H * 2);
    SPACE.backlog_input_rect = GUI_GridNextXn(4);
    KC_KeyboardField(SPACE.backlog_input, SPACE.backlog_input_rect);
    bool enter = GUI_IsFocused(SPACE.backlog_input) && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && !KC_ShiftDown();
    static char before[sizeof(SPACE.backlog_input)];
    if (enter) snprintf(before, sizeof(before), "%s", SPACE.backlog_input);
    GUI_Box field   = GUI_MakeBoxColor(SPACE.backlog_input_rect, EGUI_ThemeColor_KairosEditor);
    field.opt.font  = EGUI_Font_Default;
    GUI_Input(field, SPACE.backlog_input, SPACE.backlog_input, sizeof(SPACE.backlog_input), EGUI_Input_Multi);
    if (enter) snprintf(SPACE.backlog_input, sizeof(SPACE.backlog_input), "%s", before);
    // Talk over Keep: what is said goes into the field, kept when Keep says so
    Rectangle side          = GUI_GridNextX();
    float half              = floorf(side.height / 2);
    SPACE.backlog_talk_rect = (Rectangle){ side.x, side.y, side.width, half - 1 };
    SPACE.backlog_add_rect  = (Rectangle){ side.x, side.y + half + 1, side.width, side.height - half - 1 };
    KC_TalkButton(KC_TALK_BACKLOG, SPACE.backlog_talk_rect);
    if (GUI_Button(GUI_MakeBoxColor(SPACE.backlog_add_rect, EGUI_ThemeColor_Abstractica), "Keep", NULL) || enter) {
        if (KC_TalkState(KC_TALK_BACKLOG) != EKC_Voice_Idle) KC_AppStatus(true, "Still writing what you said");
        else KC_BacklogKeep();
    }
}

// What the project's ships finished last, under its tasks: when, what each did (the
// title of its tasks.md, else what it was asked), Open. Seen without going through the hangar
#define KC_BUILT_MAX        8

static void KC_BuiltRows(const char *repo)
{
    EGUI_ThemeColor plain = GUI_GetThemeColor();
    int built[KC_BUILT_MAX];
    int count = KC_SessionsBuilt(APP.sessions, APP.session_count, repo, built, KC_BUILT_MAX);
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_GridNextY();
    KC_CellTextColor(GUI_GridNextY(), count > 0 ? "LAST BUILT" : "LAST BUILT: no ship of this project has finished yet", KC_HANGAR_HEAD);
    for (int i = 0; i < count; i++) {
        KC_Session *ship = &APP.sessions[built[i]];
        char asked[200], when[24] = "now";
        KC_SessionTitle(ship, asked, sizeof(asked));
        time_t at = (time_t)ship->hangar_at;
        int day = ship->hangar ? KC_HangarDay(ship->hangar_at) : 0;
        if (ship->hangar && at <= 0) snprintf(when, sizeof(when), "older");
        else if (ship->hangar) strftime(when, sizeof(when), day == 0 ? "%H:%M" : day == 1 ? "Yesterday" : "%b %d", localtime(&at));
        GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
        KC_CellTextColor(GUI_GridNextXn(2), when, KC_HANGAR_DAY);
        KC_CellText(GUI_GridNextXn(8), asked[0] ? asked : ship->name, plain);
        SPACE.open_rect[built[i]] = GUI_GridNextXn(2);
        if (GUI_Button(GUI_MakeBox(SPACE.open_rect[built[i]]), "Open", NULL)) KC_SpaceOpenCockpit(built[i]);
    }
}

static void KC_BacklogRows(void)
{
    EGUI_ThemeColor plain       = GUI_GetThemeColor();
    const char *repo            = KC_BacklogRepo();
    KC_BacklogProject *project  = KC_BacklogProjectOf(&APP.backlog, repo, false);
    int count                   = project != NULL ? project->count : 0;
    bool room                   = KC_BacklogPlanRoom(KC_BacklogPlan(APP.sessions, APP.session_count), (long)time(NULL));
    GUI_GridForXY(0, KC_ROW_H, 0);
    KC_CellText(GUI_GridNextY(), count == 0 ? "No task kept for this project"
        : project->manual ? TextFormat("%d kept, each waits for Launch", count)
        : room ? TextFormat("%d kept, the next to a free ship", count)
        : TextFormat("%d kept, waiting: the plan is full", count), plain);
    for (int i = 0; i < count; i++) {
        GUI_GridForCols(KC_HANGAR_COLS, KC_ROW_H);
        KC_CellText(GUI_GridNextXn(6), TextFormat("%d %s", i + 1, KC_BacklogLine(project->tasks[i])), plain);
        SPACE.backlog_up_rect[i]     = GUI_GridNextX();
        SPACE.backlog_edit_rect[i]   = GUI_GridNextXn(2);
        SPACE.backlog_launch_rect[i] = GUI_GridNextXn(3);
        if (GUI_Button(GUI_MakeBox(SPACE.backlog_up_rect[i]), "^", NULL)) {
            KC_BacklogMoveUp(&APP.backlog, repo, i);
            KC_BacklogSave(&APP.backlog);
            break;
        }
        // Back into the field, to change it or to let it go; not over what is written there
        if (GUI_Button(GUI_MakeBox(SPACE.backlog_edit_rect[i]), "Edit", NULL)) {
            if (SPACE.backlog_input[0] != '\0') KC_AppStatus(true, "The field has a task already: keep it first");
            else if (KC_BacklogTake(&APP.backlog, repo, i, SPACE.backlog_input, sizeof(SPACE.backlog_input))) {
                KC_BacklogSave(&APP.backlog);
                GUI_SetFocus(SPACE.backlog_input);
            }
            break;
        }
        if (GUI_Button(GUI_MakeBoxColor(SPACE.backlog_launch_rect[i], EGUI_ThemeColor_Green), "Launch", NULL)) {
            KC_AppBacklogLaunch(repo, i);
            break;
        }
    }
    KC_BuiltRows(repo);
}
// < TASKS TAB

void KC_OrbitContents(GUI_Window *window)
{
    Rectangle area = window->workspace;
    KC_DrawPlainTop(window);
    GUI_GridReset(area);
    // The tabs and New ship (music and fonts are in the menu bar, Options)
    static const GUI_Tab tabs[4] = { { .label = "Active" }, { .label = "Hangar" }, { .label = "Stats" }, { .label = "Tasks" } };
    static GUI_Tabs strip = { .selected = &SPACE.orbit_tab, .count = 4, .tabs = tabs };
    GUI_GridForCols(4, KC_ROW_H);
    GUI_TabStrip(GUI_MakeBox(GUI_GridNextXn(3)), &strip);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "New ship", NULL)) KC_SpaceOpenNewShip(NULL);
    // The commander, over the fleet's tabs (Status and Clean up are in its
    // cockpit); the Tasks tab has its own field there
    SPACE.commander_rect = (Rectangle){ 0 };
    if (SPACE.orbit_tab != 3) {
        GUI_GridForCols(1, KC_ROW_H);
        SPACE.commander_rect = GUI_GridNextX();
        if (GUI_Button(GUI_MakeBoxColor(SPACE.commander_rect, EGUI_ThemeColor_Orange),
                KC_AppCommander() < 0 ? "Commander" : "Talk to commander", NULL)) {
            SPACE.talk_request  = true;
            SPACE.talk_text     = NULL;
        }
    }
    else KC_BacklogTop();
    GUI_GridForXY(0, -1, 0);
    Rectangle view = GUI_GridNextY();
    if (SPACE.orbit_tab != 0) {
        SPACE.orbit_rect = (Rectangle){ 0 };     // No canvas to draw nor to point at
        KC_HangarList(window, view, SPACE.orbit_tab == 1 ? KC_HangarRows : SPACE.orbit_tab == 2 ? KC_StatsRows : KC_BacklogRows);
        // The list has its own scroll: the window, none
        GUI_GridReset(area);
        GUI_GridForY(area.height);
        GUI_GridNextY();
        return;
    }
    int scale = (int)fmaxf(1, floorf(fminf(view.width / KC_ORBIT_MIN_W, view.height / (KC_ORBIT_MIN_W * 0.75f))));
    int width = (int)(view.width / scale), height = (int)(view.height / scale);
    SPACE.orbit_scale = scale;
    SPACE.orbit_rect  = (Rectangle){ floorf(view.x + (view.width - width * scale) / 2), floorf(view.y + (view.height - height * scale) / 2),
                                     (float)(width * scale), (float)(height * scale) };
    DrawRectangleRec(view, BLACK);
    if (IsRenderTextureValid(SPACE.orbit) && width > 0 && height > 0) {
        float w = fminf((float)width, (float)SPACE.orbit.texture.width), h = fminf((float)height, (float)SPACE.orbit.texture.height);
        DrawTexturePro(SPACE.orbit.texture, (Rectangle){ 0, 0, w, -h },
            (Rectangle){ SPACE.orbit_rect.x, SPACE.orbit_rect.y, w * scale, h * scale }, (Vector2){ 0, 0 }, 0, WHITE);
    }
    // The canvas fills the window: no scroll
    GUI_GridReset(area);
    GUI_GridForY(area.height);
    GUI_GridNextY();
}
// < ORBITAL

void KC_SpaceDraw(void)
{
    double now = GetTime();
    float dt = SPACE.last_time > 0 ? (float)fmin(0.1, now - SPACE.last_time) : 0;
    SPACE.last_time = now;
    KC_ShipsUpdate(dt);
    // A ship clicked last frame: its cockpit, after ImKairos raised the orbit
    if (SPACE.open_request >= 0 && SPACE.open_request < APP.session_count) KC_SpaceOpenCockpit(SPACE.open_request);
    SPACE.open_request = -1;
    if (SPACE.talk_request) KC_SpaceTalkCommander(SPACE.talk_text);
    SPACE.talk_request = false;
    SPACE.talk_text    = NULL;
    GUI_Window *front = GUI_GetWindowByZindex(0);
    if (front == NULL || front->minimized || front->id < KC_SHIP_WIN_ID(0) || front->id >= KC_SHIP_WIN_ID(KC_MAX_SESSIONS)) SPACE.front_cockpit = 0;

    // The orbit, at the size its window had
    GUI_Window *orbit = GUI_GetWindow(KC_ORBIT_ID);
    if (orbit != NULL && !orbit->minimized && SPACE.orbit_rect.width > 0) {
        int scale  = SPACE.orbit_scale > 0 ? SPACE.orbit_scale : 1;
        int width  = (int)(SPACE.orbit_rect.width / scale), height = (int)(SPACE.orbit_rect.height / scale);
        if (width > 0 && height > 0) {
            if (!IsRenderTextureValid(SPACE.orbit) || SPACE.orbit.texture.width != width || SPACE.orbit.texture.height != height) {
                if (IsRenderTextureValid(SPACE.orbit)) UnloadRenderTexture(SPACE.orbit);
                SPACE.orbit = LoadRenderTexture(width, height);
                SetTextureFilter(SPACE.orbit.texture, TEXTURE_FILTER_POINT);
            }
            Vector2 mouse    = GetMousePosition();
            SPACE.mouse      = (Vector2){ floorf((mouse.x - SPACE.orbit_rect.x) / scale), floorf((mouse.y - SPACE.orbit_rect.y) / scale) };
            SPACE.mouse_free = CheckCollisionPointRec(mouse, SPACE.orbit_rect) && KC_SpaceTopWindowIs(KC_ORBIT_ID);
            SPACE.width      = width;
            SPACE.height     = height;
            BeginTextureMode(SPACE.orbit);
                KC_OrbitalView();
            EndTextureMode();
        }
    } else {
        SPACE.hovered_ship = -1;
    }

    // Keys, when no ImKairos control has the keyboard and no other window is in front
    if (KC_OrbitHasKeys()) {
        if (IsKeyPressed(KEY_N)) KC_SpaceOpenNewShip(NULL);
        if (IsKeyPressed(KEY_C)) SPACE.talk_request = true;
        if (IsKeyPressed(KEY_F)) KC_SpaceToggleFont();
        if (IsKeyPressed(KEY_M)) KC_MusicToggle();
        for (int key = KEY_ONE; key <= KEY_NINE; key++)
            if (IsKeyPressed(key) && key - KEY_ONE < APP.session_count) KC_SpaceOpenCockpit(key - KEY_ONE);
    }

    // The scenes of the cockpits in sight, drawn into their windows later
    for (int i = 0; i < APP.session_count; i++) {
        if (!KC_SpaceCockpitShown(i) || !KC_CockpitWantsArt(GUI_GetWindow(KC_SHIP_WIN_ID(i)), i)) continue;
        KC_Cockpit *cockpit = &SPACE.cockpits[i];
        if (!IsRenderTextureValid(cockpit->scene)) {
            cockpit->scene = LoadRenderTexture(KC_SPACE_W, KC_SPACE_H);
            SetTextureFilter(cockpit->scene.texture, TEXTURE_FILTER_POINT);
        }
        BeginTextureMode(cockpit->scene);
            KC_CockpitScene(i);
        EndTextureMode();
    }
}
#endif
// < MODULE: UI SPACE
