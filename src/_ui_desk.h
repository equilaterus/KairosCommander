#pragma once
// > MODULE: UI DESK
// What is around the windows: the toolbar, the status bar and the docking of
// the three main windows.
//
// Docking is ImKairos's (_dock.h): a layout of three slots, the left column
// and the right one split in two, sized from the workspace. Dragging a title
// undocks the window; dropping it on a slot's target docks it there (a window
// already there swaps), Shift moves without docking; dragging the edge
// between two slots resizes them. The workspace keeps each window's slot,
// its floating shape and the slots' sizes.
#include "_ui_project.h"

#define KC_TOP_H        38
#define KC_BOTTOM_H     32

#define KC_LOOK_WINDOWS EGUI_ThemeColor_Gray
#define KC_LOOK_NAV     EGUI_ThemeColor_Gray
#define KC_LOOK_TERM    EGUI_ThemeColor_Abstractica
#define KC_LOOK_EDITOR  EGUI_ThemeColor_Abstractica

// > INDEX
Rectangle KC_DeskLimits(void);
void    KC_DeskOpenWindow(EKC_Win win);
void    KC_DeskOpenLauncher(bool show);
void    KC_DeskSetupLook(GUI_Setup *setup);
void    KC_DeskApplyLayout(void);
void    KC_DeskDockAll(void);
void    KC_DeskCapture(void);
void    KC_DeskBars(void);
void    KC_DeskShortcuts(void);
void    KC_DeskFrame(GUI_State *state, bool update);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_WIN_TITLES[EKC_Win_Count] = { "Project", "Editor", "Terminal" };
static void (*KC_WIN_CONTENTS[EKC_Win_Count])(GUI_Window *) = { KC_ExplorerContents, KC_EditorContents, KC_TerminalContents };

// ShareTech for the chrome, Gray windows and bars, the editor and the
// terminal in Abstractica. Text areas keep Unifont
// (KC_Mono): monospaced, so columns line up.
void KC_DeskSetupLook(GUI_Setup *setup)
{
    GUI_FontSetup *share = &setup->fonts[EGUI_Font_ShareTech];
    Font font = GUI_LoadFontLatin1(BROKY_FNT_ROOT "/ShareTech-Regular.ttf", 20);
    if (!IsFontValid(font)) return;     // Unifont stays the font
    GUI_UnloadFontAtlas(&share->atlas);
    share->atlas_reload_size    = 0;
    share->custom               = font;
    SetTextureFilter(share->custom.texture, share->texture_filter);
    setup->font                 = EGUI_Font_ShareTech;
}

Rectangle KC_DeskLimits(void)
{
    return (Rectangle){ 0, KC_TOP_H, (float)GetScreenWidth(), (float)GetScreenHeight() - KC_TOP_H - KC_BOTTOM_H };
}

static bool KC_DeskVisible(EKC_Win win)
{
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    return window != NULL && !window->minimized;
}

void KC_DeskOpenWindow(EKC_Win win)
{
    KC_Placement *placement = &APP.workspace.windows[win];
    GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_WIN_ID(win), KC_WIN_CONTENTS[win]);
    opt.title           = KC_WIN_TITLES[win];
    opt.focused_face    = false;
    opt.colors          = win == EKC_Win_Terminal ? KC_LOOK_TERM : win == EKC_Win_Editor ? KC_LOOK_EDITOR : KC_LOOK_WINDOWS;
    opt.shape           = (Rectangle){ placement->x, placement->y, placement->width, placement->height };
    GUI_OpenWindowOpt(opt);
    if (placement->docked) GUI_DockWindow(opt.id, placement->slot);
}

void KC_DeskOpenLauncher(bool show)
{
    GUI_Window *window = GUI_GetWindow(KC_LAUNCHER_ID);
    if (window == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_LAUNCHER_ID, KC_LauncherContents);
        opt.title           = "Projects";
        opt.colors          = KC_LOOK_WINDOWS;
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
// The workspace's layout: the slots sized as it says, each window docked in
// its slot or floating in its shape
void KC_DeskApplyLayout(void)
{
    float left  = Clamp(APP.workspace.explorer_width, 0.1f, 0.7f);
    float down  = Clamp(APP.workspace.terminal_height, 0.1f, 0.85f);
    GUI_SetDockLayout(EGUI_DockLayout_LeftMain);
    Rectangle *rects = GUI_CTX.state->dock_rects;
    rects[EKC_Win_Explorer] = (Rectangle){ 0, 0, left, 1 };
    rects[EKC_Win_Editor]   = (Rectangle){ left, 0, 1 - left, 1 - down };
    rects[EKC_Win_Terminal] = (Rectangle){ left, 1 - down, 1 - left, down };
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window      = GUI_GetWindow(KC_WIN_ID(i));
        KC_Placement *placement = &APP.workspace.windows[i];
        if (window == NULL) continue;
        Rectangle shape = { placement->x, placement->y, placement->width, placement->height };
        if (window->docked) window->float_shape = shape;
        else                window->shape = shape;
        if (placement->docked)      GUI_DockWindow(window->id, placement->slot);
        else if (window->docked)    GUI_UndockWindow(window->id);
    }
}

// Every main window shown and docked in its own slot, the slots' sizes kept
void KC_DeskDockAll(void)
{
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        if (window == NULL) KC_DeskOpenWindow(i);
        else {
            if (window->maximized) GUI_UnmaximizeWindow(window->id);
            GUI_RestoreWindow(window->id);
        }
    }
    for (int i = 0; i < EKC_Win_Count; i++) {
        if (GUI_GetDockedWindow(i) != KC_WIN_ID(i)) GUI_UndockWindow(GUI_GetDockedWindow(i));
        GUI_DockWindow(KC_WIN_ID(i), i);
    }
    KC_AppStatus(false, "All windows docked");
}

// The windows as the user left them, into the workspace
void KC_DeskCapture(void)
{
    const Rectangle *rects = GUI_CTX.state->dock_rects;
    if (GUI_CTX.state->dock_layout == EGUI_DockLayout_LeftMain) {
        APP.workspace.explorer_width    = rects[EKC_Win_Explorer].width;
        APP.workspace.terminal_height   = rects[EKC_Win_Terminal].height;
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
// < DOCKING

// > BARS
static void KC_DeskToggleWindow(EKC_Win win)
{
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    if (window == NULL)             KC_DeskOpenWindow(win);
    else if (window->minimized)     GUI_RestoreWindow(window->id);
    else                            GUI_MinimizeWindow(window->id);
}

static void KC_DeskSetScale(int scale)
{
    KC_MonoSetScale(&APP.mono, scale);
    APP.settings.font_scale = APP.mono.scale;
    KC_SettingsSave(&APP.settings);
    KC_AppStatus(false, "Text scale %dx", APP.mono.scale);
}

static void KC_DeskCommandsFile(void)
{
    char path[KC_PATH_MAX + 64];
    if (!APP.project_open) return;
    if (!KC_CommandsCreateFile(APP.project, &APP.commands)) {
        KC_AppStatus(true, "Cannot create %s", KC_PROJECT_INI);
        return;
    }
    snprintf(path, sizeof(path), "%s/%s", APP.project, KC_PROJECT_INI);
    KC_AppOpenFile(path, 0);
    KC_AppStatus(false, "Edit the commands and save: they apply on the next run");
}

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

void KC_DeskBars(void)
{
    bool project = APP.project_open;
    GUI_ResetStyleDefaults();
    GUI_SetThemeColors(KC_LOOK_NAV);
    GUI_GridReset((Rectangle){ 2, 2, (float)GetScreenWidth() - 4, KC_TOP_H - 4 });
    GUI_GridForCols(16, KC_TOP_H - 4);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Abstractica), "Projects", NULL)) KC_DeskOpenLauncher(true);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL)) KC_AppSaveDoc(APP.doc_selected);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save all", NULL)) KC_AppSaveAll();
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Build F7", NULL) && project) KC_AppRunCommand(EKC_Cmd_Build);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Run F5", NULL) && project) KC_AppRunCommand(EKC_Cmd_Run);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Test F6", NULL) && project) KC_AppRunCommand(EKC_Cmd_Test);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Stop", NULL)) KC_AppStop();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Commands", NULL)) KC_DeskCommandsFile();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Shell", NULL)) KC_AppNewTerminal("shell", NULL);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Claude", NULL)) KC_TerminalStartClaude(NULL);
    for (int i = 0; i < EKC_Win_Count; i++) {
        EGUI_ThemeColor color = KC_DeskVisible(i) ? KC_LOOK_NAV : EGUI_ThemeColor_Red;
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), color), KC_WIN_TITLES[i], NULL)) KC_DeskToggleWindow(i);
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Dock all", NULL)) KC_DeskDockAll();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Text -", NULL)) KC_DeskSetScale(APP.mono.scale - 1);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Text +", NULL)) KC_DeskSetScale(APP.mono.scale + 1);

    // Status: the last message, the last command, memory
    GUI_GridReset((Rectangle){ 2, (float)GetScreenHeight() - KC_BOTTOM_H + 2, (float)GetScreenWidth() - 4, KC_BOTTOM_H - 4 });
    GUI_GridForCols(8, KC_BOTTOM_H - 4);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(5), APP.status_error ? EGUI_ThemeColor_Red : KC_LOOK_NAV), APP.status);
    if (APP.command_active) {
        int slot = APP.command_term[APP.last_command];
        bool running = slot >= 0 && APP.terms[slot].running;
        int status = slot >= 0 ? APP.terms[slot].exit_status : -1;
        const char *name = KC_CommandName(APP.last_command);
        EGUI_ThemeColor color = running ? EGUI_ThemeColor_Abstractica : status == 0 ? EGUI_ThemeColor_Green : EGUI_ThemeColor_Red;
        const char *text = running ? TextFormat("%s: running %.0f s", name, GetTime() - APP.command_started)
                         : status == 0 ? TextFormat("%s: OK", name) : TextFormat("%s: exit %d", name, status);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(2), color), text);
    } else {
        GUI_Text(GUI_MakeBox(GUI_GridNextXn(2)), project ? (APP.commands.from_file ? "commands: .kairos-commander.ini" : "commands: guessed") : "");
    }
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), TextFormat("%ld MiB", KC_DeskMemoryKiB() / 1024));
}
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

// One frame of the IDE: shortcuts, windows, bars, then the GUI buffer on
// screen with the splash and the cursor. Without `update` the last buffer
// is shown again (nothing happened: no input, no output).
void KC_DeskFrame(GUI_State *state, bool update)
{
    if (update) {
        KC_DeskShortcuts();
        APP.limits = KC_DeskLimits();
        BeginTextureMode(state->buffer);
            ClearBackground(GUI_GetThemeColors(KC_LOOK_NAV).bg_color_0);
            // ImKairos's Voronoi wallpaper, tinted as in its smoke demo
            if (IsTextureValid(APP.wallpaper))
                DrawTextureEx(APP.wallpaper, (Vector2){ 0, 0 }, 0, 2,
                    GUI_GetThemeColors(EGUI_ThemeColor_Gray).bg_color_3);
            GUI_BeginDraw(EGUI_Cursor_Default);
                GUI_UpdateAndDrawWindows(APP.limits);
                KC_DeskCapture();
                KC_DeskBars();
            GUI_EndDraw();
        EndTextureMode();
    }
    BeginDrawing();
        ClearBackground(BLACK);
        DrawTextureRec(state->buffer.texture, FlipYRec(GetSourceRec(state->buffer.texture)), (Vector2){ 0, 0 }, WHITE);
        KC_DeskSplash(GetTime() - APP.started);
        GUI_DrawCursor();
    EndDrawing();
}
// < FRAME

// > SHORTCUTS
// F-keys and Ctrl+` always; the other shortcuts only when the keyboard is
// not with a terminal, which takes every key
void KC_DeskShortcuts(void)
{
    bool ctrl = KC_CtrlDown(), shift = KC_ShiftDown();
    bool in_terminal = GUI_CTX.temp->control_focus_ptr == KC_TERMINAL_FOCUS;
    if (IsKeyPressed(KEY_F5) && shift)  KC_AppStop();
    else if (IsKeyPressed(KEY_F5))      KC_AppRunCommand(EKC_Cmd_Run);
    if (IsKeyPressed(KEY_F6))           KC_AppRunCommand(EKC_Cmd_Test);
    if (IsKeyPressed(KEY_F7))           KC_AppRunCommand(EKC_Cmd_Build);
    if (ctrl && IsKeyPressed(KEY_GRAVE)) {
        if (in_terminal) APP.editor_focus_request = true;
        else { APP.term_focus_request = true; KC_AppShowWindow(EKC_Win_Terminal); }
    }
    if (in_terminal || !ctrl) return;
    if (IsKeyPressed(KEY_S) && shift)   KC_AppSaveAll();
    else if (IsKeyPressed(KEY_S))       KC_AppSaveDoc(APP.doc_selected);
    if (IsKeyPressed(KEY_O))            KC_DeskOpenLauncher(true);
    if (IsKeyPressed(KEY_W) && APP.doc_selected >= 0) {
        if (APP.docs[APP.doc_selected].dirty) { APP.prompt = EKC_Prompt_CloseDoc; APP.prompt_doc = APP.doc_selected; }
        else KC_AppCloseDoc(APP.doc_selected);
    }
    if (KC_KeyRepeat(KEY_TAB) && APP.doc_count > 0) {
        KC_AppSelectDoc((APP.doc_selected + (shift ? APP.doc_count - 1 : 1)) % APP.doc_count);
        APP.editor_focus_request = true;
    }
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))        KC_DeskSetScale(APP.mono.scale + 1);
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))   KC_DeskSetScale(APP.mono.scale - 1);
}
// < SHORTCUTS
#endif
// < MODULE: UI DESK
