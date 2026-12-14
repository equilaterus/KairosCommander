// Kairos Commander: a native IDE for agent-assisted development.
//
// One translation unit, as ImKairos: this file includes every module with
// its implementation. Modules, from the bottom up:
//
//   _syntax.h _document.h _project.h _explorer.h _terminal.h   no drawing, tested in tst/
//   _app.h                                                      state and actions
//   _ui_text.h _ui_editor.h _ui_terminal.h _ui_project.h        the windows
//   _ui_desk.h                                                  docking, bars, shortcuts
//   _script.h                                                   KC_SCRIPT, headless checks
#define IDE_SYNTAX_HL 0
#define IMPLEMENT_ALL 1
#define STB_TRUETYPE_IMPLEMENTATION
#include "3rd/stb_truetype.h"
#include "global.h"
#include "gui.h"

#include "_script.h"

#define KC_SPLASH_S     1.6
#define KC_IDLE_S       1.5     // Without input or output this long, draw fewer frames
#define KC_FPS          60
#define KC_IDLE_FPS     15

static GUI_State    KC_GUI_STATE;
static GUI_Setup    KC_GUI_SETUP;
static GUI_Temp     KC_GUI_TEMP;

static double KC_Milliseconds(struct timespec from)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)(now.tv_sec - from.tv_sec) * 1000.0 + (double)(now.tv_nsec - from.tv_nsec) / 1e6;
}

static bool KC_InputActivity(void)
{
    if (Vector2Length(GetMouseDelta()) > 0 || GetMouseWheelMove() != 0 || IsWindowResized()) return true;
    for (int button = 0; button <= MOUSE_BUTTON_BACK; button++)
        if (IsMouseButtonDown(button)) return true;
    for (int key = KEY_SPACE; key <= KEY_KB_MENU; key++)
        if (IsKeyDown(key)) return true;
    return false;
}

static void KC_DrawSplash(double elapsed)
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

static void KC_SaveWindowSettings(void)
{
    APP.settings.maximized = IsWindowMaximized();
    if (!APP.settings.maximized) {
        Vector2 position    = GetWindowPosition();
        APP.settings.width  = GetScreenWidth();
        APP.settings.height = GetScreenHeight();
        APP.settings.x      = (int)position.x;
        APP.settings.y      = (int)position.y;
    }
    KC_SettingsSave(&APP.settings);
}

int main(int argc, char **argv)
{
    struct timespec process_start;
    clock_gettime(CLOCK_MONOTONIC, &process_start);
    if (getcwd(APP.launch_dir, sizeof(APP.launch_dir)) == NULL) snprintf(APP.launch_dir, sizeof(APP.launch_dir), "/");
    signal(SIGPIPE, SIG_IGN);
    KC_AppInit();

    // The GUI's art is found from the executable; projects use absolute paths
    InitArtWorkingDirectory();
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(APP.settings.width, APP.settings.height, "Kairos Commander");
    SetExitKey(KEY_NULL);
    if (APP.settings.x >= 0 && APP.settings.y >= 0) SetWindowPosition(APP.settings.x, APP.settings.y);
    if (APP.settings.maximized) MaximizeWindow();
    SetWindowMinSize(800, 500);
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
    KC_GUI_TEMP  = GUI_MakeTempDefault();
    GUI_SetContext(&KC_GUI_STATE, &KC_GUI_SETUP, &KC_GUI_TEMP);
    if (!KC_MonoLoad(&APP.mono, APP.settings.font_scale)) {
        fprintf(stderr, "Cannot load %s\n", KC_MONO_PATH);
        return 1;
    }
    APP.splash  = LoadTexture(BROKY_AI_ROOT "/commander.png");
    APP.started = GetTime();
    APP.limits  = KC_DeskLimits();

    KC_DeskOpenLauncher(false);
    for (int i = 0; i < EKC_Win_Count; i++) KC_DeskOpenWindow(i);
    bool opened = false;
    if (argc > 1)                           opened = KC_AppOpenProject(argv[1]);
    else if (APP.history.last[0] != '\0')   opened = KC_AppOpenProject(APP.history.last);
    if (!opened) KC_DeskOpenLauncher(true);
    KC_AppStatus(false, "Kairos Commander ready");

    int frames = 0;
    while (!APP.quit) {
        double now = GetTime();
        if (KC_InputActivity()) APP.last_activity = now;
        SetTargetFPS(now - APP.last_activity < KC_IDLE_S ? KC_FPS : KC_IDLE_FPS);
        KC_AppPoll(now);
        KC_ScriptStep(now);
        KC_DeskShortcuts();
        // Closing the window keeps unsaved text for the next time
        if (WindowShouldClose()) APP.quit = true;

        KC_DeskBeforeWindows();
        BeginTextureMode(KC_GUI_STATE.buffer);
            ClearBackground(GUI_GetThemeColors(EGUI_ThemeColor_Gray).bg_color_0);
            GUI_BeginDraw(EGUI_Cursor_Default);
                GUI_UpdateAndDrawWindows(APP.limits);
                KC_DeskAfterWindows();
                KC_DeskBars();
            GUI_EndDraw();
        EndTextureMode();
        BeginDrawing();
            ClearBackground(BLACK);
            DrawTextureRec(KC_GUI_STATE.buffer.texture, FlipYRec(GetSourceRec(KC_GUI_STATE.buffer.texture)),
                (Vector2){ 0, 0 }, WHITE);
            KC_DrawSplash(GetTime() - APP.started);
            GUI_DrawCursor();
        EndDrawing();

        frames++;
        if (frames == 1) fprintf(stderr, "KC_METRICS first_frame_ms=%.1f\n", KC_Milliseconds(process_start));
        if (frames == 180) fprintf(stderr, "KC_METRICS rss_kib=%ld\n", KC_DeskMemoryKiB());
    }

    KC_SaveWindowSettings();
    KC_AppCloseProject();
    KC_HistorySave(&APP.history);
    KC_MonoUnload(&APP.mono);
    if (IsTextureValid(APP.splash)) UnloadTexture(APP.splash);
    GUI_UnloadSetup(&KC_GUI_SETUP);
    GUI_UnloadState(&KC_GUI_STATE);
    CloseWindow();
    return 0;
}
