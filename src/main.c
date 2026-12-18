// Kairos Commander: a native IDE for agent-assisted development.
//
// One translation unit, as ImKairos: this file includes every module with
// its implementation. Modules, from the bottom up:
//
//   _project.h _explorer.h _terminal.h                         no drawing, tested in tst/
//   _check.h                                                    the project against the others (tested)
//   _app.h                                                      state and actions
//   _ui_text.h _ui_editor.h _ui_terminal.h _ui_project.h        the windows
//   _session.h                                                  agent sessions: hooks, worktrees (tested)
//   _git.h                                                      branch, commits and diffs (tested)
//   _sync.h                                                     a checkout synced before a restart (tested)
//   _backlog.h                                                  the tasks kept for later, per project (tested)
//   _ui_diff.h _ui_space.h                                      the Git tab and the Diff window; Orbital and Cockpit views
//   _ui_check.h                                                 the Instructions window
//   _gamepad.h                                                  Steam Input and the gamepad (tested)
//   _keyboard_input.h _keyboard.h                               the on-screen keyboard, for ImKairos later
//   _voice.h                                                    dictation (tested)
//   _ui_desk.h                                                  the frame, docking, shortcuts
//   _wallpaper.h                                                the land behind (DOS golf style)
//   _script.h                                                   KC_SCRIPT, headless checks
#define IDE_SYNTAX_HL 0
#define IMPLEMENT_ALL 1
#define GUI_SHADOWS   0     // Flat windows and menus: no shadows
#define GUI_BORDERS   0     // and no outline around windows
#define STB_TRUETYPE_IMPLEMENTATION
#include "3rd/stb_truetype.h"
#include "_keyboard_input.h"     // Before ImKairos: the input of the on-screen keyboard
#include "global.h"
#include "gui.h"

#include "_wallpaper.h"         // Before the desk, which draws it
#include "_script.h"

#define KC_IDLE_S       1.5     // Without input or output this long, draw fewer frames
#define KC_FPS          60
#define KC_IDLE_FPS     30      // The ships keep moving: fewer frames, all drawn

static GUI_State    KC_GUI_STATE;
static GUI_Setup    KC_GUI_SETUP;
static GUI_Temp     KC_GUI_TEMP;

// SIGTERM or SIGHUP (the session ends): close as the window's button does
static void KC_OnSignal(int signal_number)
{
    (void)signal_number;
    APP.quit = true;
}

// The executable again in this same process (a debugger goes on with it, and the
// terminals' processes stay its children), as it was started but for the project
// in its arguments: it is already a ship. One that does not start: this one again
static int KC_RestartNow(const char *program, const char *ships, bool handed)
{
    char *rest = KC_ScriptRest() != NULL ? strdup(KC_ScriptRest()) : NULL;
    if (rest != NULL) setenv("KC_SCRIPT", rest, 1);
    else unsetenv("KC_SCRIPT");
    free(rest);
    setenv("KC_RESTART_SHIPS", ships, 1);
    if (chdir(APP.launch_dir) != 0) perror(APP.launch_dir);
    // What the libraries left open is not for the new one
    for (int fd = 3, count = (int)sysconf(_SC_OPEN_MAX); fd < count && fd < 4096; fd++) fcntl(fd, F_SETFD, FD_CLOEXEC);
    for (int i = 0; handed && i < KC_MAX_TERMS; i++)
        if (APP.term_used[i]) KC_TermInherit(&APP.terms[i]);
    execl(APP.executable, program, (char *)NULL);
    setenv("KC_RESTART_FAILED", strerror(errno), 1);
    fprintf(stderr, "%s: %s\n", APP.executable, getenv("KC_RESTART_FAILED"));
    execl("/proc/self/exe", program, (char *)NULL);     // Also when a build replaced its file
    perror("/proc/self/exe");
    return 1;
}

static double KC_Milliseconds(struct timespec from)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)(now.tv_sec - from.tv_sec) * 1000.0 + (double)(now.tv_nsec - from.tv_nsec) / 1e6;
}

static bool KC_InputActivity(void)
{
    if (KC_KEYS.captured && KC_RawMouseDown()) return true;
    if (Vector2Length(GetMouseDelta()) > 0 || GetMouseWheelMove() != 0 || IsWindowResized()) return true;
    for (int button = 0; button <= MOUSE_BUTTON_BACK; button++)
        if (IsMouseButtonDown(button)) return true;
    for (int key = KEY_SPACE; key <= KEY_KB_MENU; key++)
        if (IsKeyDown(key)) return true;
    return false;
}

static void KC_SaveWindowSettings(void)
{
    Rectangle shape;
    KC_DeskWindowShape(&shape, &APP.settings.maximized);
    if (!APP.settings.maximized) {
        APP.settings.width  = (int)shape.width;
        APP.settings.height = (int)shape.height;
        APP.settings.x      = (int)shape.x;
        APP.settings.y      = (int)shape.y;
    }
    KC_SettingsSave(&APP.settings);
}

int main(int argc, char **argv)
{
    struct timespec process_start;
    clock_gettime(CLOCK_MONOTONIC, &process_start);
    if (getcwd(APP.launch_dir, sizeof(APP.launch_dir)) == NULL) snprintf(APP.launch_dir, sizeof(APP.launch_dir), "/");
    if (!KC_ScriptHeadless(argv)) return 1;
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, KC_OnSignal);
    signal(SIGHUP, KC_OnSignal);
    KC_AppInit();

    // The GUI's art is found from the executable; projects use absolute paths
    InitArtWorkingDirectory();
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(APP.settings.width, APP.settings.height, "Kairos Commander");
    SetExitKey(KEY_NULL);
    if (APP.settings.x >= 0 && APP.settings.y >= 0) SetWindowPosition(APP.settings.x, APP.settings.y);
    SetWindowMinSize(800, 500);
    if (APP.settings.fullscreen)        KC_DeskFullscreen();
    else if (APP.settings.maximized)    MaximizeWindow();
    SetTargetFPS(KC_FPS);
    HideCursor();

    // The GUI buffer covers the largest monitor
    Vector2 screen_max = { 1920, 1080 };
    for (int i = 0; i < GetMonitorCount(); i++) {
        screen_max.x = fmaxf(screen_max.x, (float)GetMonitorWidth(i));
        screen_max.y = fmaxf(screen_max.y, (float)GetMonitorHeight(i));
    }
    KC_GUI_STATE = GUI_MakeStateDefault(screen_max);
    KC_GUI_SETUP = GUI_LoadSetupDefault();
    KC_DeskSetupLook(&KC_GUI_SETUP);
    // ImKairos's own settings (shadows, scroll speed, tab width...) from
    // gui.ini next to settings.ini; no file keeps the defaults
    char gui_ini[KC_PATH_MAX];
    if (KC_ConfigPath("gui.ini", gui_ini, sizeof(gui_ini))) GUI_LoadSettings(&KC_GUI_SETUP, &KC_GUI_STATE, gui_ini);
    KC_GUI_TEMP  = GUI_MakeTempDefault();
    GUI_SetContext(&KC_GUI_STATE, &KC_GUI_SETUP, &KC_GUI_TEMP);
    if (!KC_MonoLoad(&APP.mono, APP.settings.font_scale)) {
        fprintf(stderr, "Cannot load %s\n", KC_MONO_PATH);
        return 1;
    }
    APP.mono.pixel = APP.settings.pixel_font;
    APP.splash      = LoadTexture(BROKY_AI_ROOT "/commander.png");
    // Much smaller in the Project window's Home tab
    GenTextureMipmaps(&APP.splash);
    SetTextureFilter(APP.splash, TEXTURE_FILTER_TRILINEAR);
    // A new landscape each time, made for the screen by the desk (KC_DeskWallpaper)
    APP.wallpaper_seed = (unsigned)GetRandomValue(0, 0xffff);
    if (!KC_LandLoad(&APP.land, KC_LAND_DIR)) fprintf(stderr, "No art in %s: the wallpaper without it\n", KC_LAND_DIR);
    APP.started = GetTime();
    APP.limits  = KC_DeskLimits();

    // The Orbital view with the sessions of last time, dormant until selected;
    // the IDE windows open from a cockpit
    KC_SpaceLoad();
    KC_MusicStart();
    KC_SessionsLoad(APP.sessions, &APP.session_count);
    KC_DeskOpenLauncher(false);
    KC_DeskSetupLayout();
    KC_DeskDockAll();
    // After File > Restart: not for the processes started from here
    char ships[KC_MAX_SESSIONS * 48] = "";
    if (getenv("KC_RESTART_SHIPS") != NULL) snprintf(ships, sizeof(ships), "%s", getenv("KC_RESTART_SHIPS"));
    unsetenv("KC_RESTART_SHIPS");
    int going_on = KC_AppTakeOver();
    KC_DeskWakeShips(ships);
    if (argc > 1 || APP.session_count == 0) KC_SpaceOpenNewShip(argc > 1 ? argv[1] : NULL);
    KC_AppStatus(false, "Kairos Commander ready: %d ship%s in orbit", APP.session_count, APP.session_count == 1 ? "" : "s");
    if (going_on > 0) KC_AppStatus(false, "Kairos Commander restarted: %d process%s went on", going_on, going_on == 1 ? "" : "es");
    if (getenv("KC_RESTART_FAILED") != NULL) KC_AppStatus(true, "The new version did not start, this is the one before: %s", getenv("KC_RESTART_FAILED"));
    unsetenv("KC_RESTART_FAILED");

    int frames = 0;
    while (!APP.quit) {
        double now = GetTime();
        if (KC_InputActivity()) APP.last_activity = now;
        bool idle = now - APP.last_activity > KC_IDLE_S && now - APP.started > 3;
        SetTargetFPS(idle ? KC_IDLE_FPS : KC_FPS);
        KC_AppPoll(now);
        KC_MusicUpdate();
        KC_ScriptStep(now);
        // Closing the window keeps unsaved text for the next time
        if (WindowShouldClose()) APP.quit = true;
        KC_DeskFrame(&KC_GUI_STATE, true);

        frames++;
        if (frames == KC_FPS) KC_AppHandoverDone();     // Up and drawing
        if (frames == 1) fprintf(stderr, "KC_METRICS first_frame_ms=%.1f\n", KC_Milliseconds(process_start));
        if (frames == 180) fprintf(stderr, "KC_METRICS rss_kib=%ld\n", KC_DeskMemoryKiB());
    }

    KC_DeskAwakeShips(ships, sizeof(ships));
    KC_SaveWindowSettings();
    KC_AppCloseProject();
    // Claude Code ends with the IDE and each session resumes the next time, but
    // for a restart: the next executable takes them as they are
    bool handed = APP.restart && KC_AppHandOver();
    if (APP.restart && !handed) KC_AppInterrupted();
    KC_AppSaveSessions();
    if (!handed) KC_AppCloseAllTerminals();
    for (int i = 0; i < APP.session_count; i++) KC_SessionFree(&APP.sessions[i]);
    KC_MusicStop();
    KC_VoiceCancel(&SPACE.voice);
    KC_ProcFree(&APP.rebuild);
    KC_KeyboardUnload();
    KC_SpaceUnload();
    KC_HistorySave(&APP.history);
    KC_BacklogFree(&APP.backlog);
    KC_MonoUnload(&APP.mono);
    if (IsTextureValid(APP.splash)) UnloadTexture(APP.splash);
    if (IsTextureValid(APP.wallpaper)) UnloadTexture(APP.wallpaper);
    if (IsTextureValid(APP.plates)) UnloadTexture(APP.plates);
    KC_LandFree(&APP.land);
    GUI_UnloadSetup(&KC_GUI_SETUP);
    GUI_UnloadState(&KC_GUI_STATE);
    CloseWindow();
    if (APP.restart) return KC_RestartNow(argv[0], ships, handed);
    return 0;
}
