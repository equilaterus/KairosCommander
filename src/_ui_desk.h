#pragma once
// > MODULE: UI DESK
// What is around the windows: the toolbar, the status bar, the docking of
// the three main windows and the splitters between them.
//
// Docking: a docked window is put in its slot every frame. Dragging it by its
// title more than a few pixels undocks it; dropping a floating window on the
// box shown in the middle of its slot docks it again (Shift: no). Resizing a
// docked window, or dragging the gaps between them, moves the splits.
#include "_ui_project.h"

#define KC_TOP_H        34
#define KC_BOTTOM_H     28
#define KC_GAP          4
#define KC_UNDOCK_PX    12

// > INDEX
Rectangle KC_DeskLimits(void);
void    KC_DeskOpenWindow(EKC_Win win);
void    KC_DeskOpenLauncher(bool show);
void    KC_DeskBeforeWindows(void);
void    KC_DeskAfterWindows(void);
void    KC_DeskBars(void);
void    KC_DeskShortcuts(void);
void    KC_DeskFrame(GUI_State *state, bool update);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static const char *KC_WIN_TITLES[EKC_Win_Count] = { "Project", "Editor", "Terminal" };
static void (*KC_WIN_CONTENTS[EKC_Win_Count])(GUI_Window *) = { KC_ExplorerContents, KC_EditorContents, KC_TerminalContents };

static Vector2  KC_MoveStart;
static bool     KC_MovePending;     // A docked window is held by its title, not undocked yet

Rectangle KC_DeskLimits(void)
{
    return (Rectangle){ 0, KC_TOP_H, (float)GetScreenWidth(), (float)GetScreenHeight() - KC_TOP_H - KC_BOTTOM_H };
}

static bool KC_DeskVisible(EKC_Win win)
{
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    return window != NULL && !window->minimized;
}

// Slots of the windows when `docked` of each says so
static void KC_DeskSlots(Rectangle limits, const bool docked[EKC_Win_Count], Rectangle slots[EKC_Win_Count])
{
    Rectangle min = GUI_MIN_WIN_RECT;
    float explorer_w = Clamp(APP.workspace.explorer_width * limits.width, min.width, fmaxf(min.width, limits.width - min.width - KC_GAP));
    Rectangle right = limits;
    slots[EKC_Win_Explorer] = (Rectangle){ limits.x, limits.y, explorer_w, limits.height };
    if (docked[EKC_Win_Explorer]) {
        right.x     += explorer_w + KC_GAP;
        right.width -= explorer_w + KC_GAP;
    }
    float terminal_h = Clamp(APP.workspace.terminal_height * right.height, min.height, fmaxf(min.height, right.height - min.height - KC_GAP));
    if (docked[EKC_Win_Editor] && docked[EKC_Win_Terminal]) {
        slots[EKC_Win_Editor]   = (Rectangle){ right.x, right.y, right.width, right.height - terminal_h - KC_GAP };
        slots[EKC_Win_Terminal] = (Rectangle){ right.x, right.y + right.height - terminal_h, right.width, terminal_h };
    } else {
        slots[EKC_Win_Editor]   = right;
        slots[EKC_Win_Terminal] = right;
    }
}

static void KC_DeskCurrentSlots(Rectangle slots[EKC_Win_Count], bool docked[EKC_Win_Count])
{
    for (int i = 0; i < EKC_Win_Count; i++) docked[i] = APP.workspace.windows[i].docked && KC_DeskVisible(i);
    KC_DeskSlots(APP.limits, docked, slots);
}

// The box a floating window is dropped on to dock again
static Rectangle KC_DeskDropBox(EKC_Win win)
{
    bool docked[EKC_Win_Count];
    Rectangle slots[EKC_Win_Count];
    for (int i = 0; i < EKC_Win_Count; i++) docked[i] = (APP.workspace.windows[i].docked && KC_DeskVisible(i)) || i == (int)win;
    KC_DeskSlots(APP.limits, docked, slots);
    Rectangle slot = slots[win];
    float width = fminf(slot.width * 0.5f, 240), height = fminf(slot.height * 0.4f, 90);
    return (Rectangle){ slot.x + (slot.width - width) / 2, slot.y + (slot.height - height) / 2, width, height };
}

void KC_DeskOpenWindow(EKC_Win win)
{
    KC_Placement *placement = &APP.workspace.windows[win];
    GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_WIN_ID(win), KC_WIN_CONTENTS[win]);
    opt.title           = KC_WIN_TITLES[win];
    opt.focused_face    = false;
    opt.colors          = win == EKC_Win_Terminal ? EGUI_ThemeColor_Abstractica : EGUI_ThemeColor_Gray;
    opt.shape           = (Rectangle){ placement->x, placement->y, placement->width, placement->height };
    GUI_OpenWindowOpt(opt);
}

void KC_DeskOpenLauncher(bool show)
{
    GUI_Window *window = GUI_GetWindow(KC_LAUNCHER_ID);
    if (window == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_LAUNCHER_ID, KC_LauncherContents);
        opt.title           = "Projects";
        opt.colors          = EGUI_ThemeColor_Green;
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
void KC_DeskBeforeWindows(void)
{
    Rectangle slots[EKC_Win_Count];
    bool docked[EKC_Win_Count];
    APP.limits = KC_DeskLimits();
    KC_DeskCurrentSlots(slots, docked);
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        if (window != NULL && docked[i] && !window->maximized) window->shape = slots[i];
    }
}

static void KC_DeskTrackWindows(void)
{
    Rectangle slots[EKC_Win_Count];
    bool docked[EKC_Win_Count];
    KC_DeskCurrentSlots(slots, docked);
    EGUI_WindowAction action = GUI_CTX.temp->window_current_action;
    GUI_Window *front   = GUI_CountWindows() > 0 ? GUI_GetWindowByZindex(0) : NULL;
    Vector2 mouse       = GUI_CTX.temp->cursor_current;

    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        KC_Placement *placement = &APP.workspace.windows[i];
        if (window == NULL || window->minimized) continue;
        bool held = window == front;
        if (docked[i] && held && action == EGUI_WindowAction_Moving && !window->maximized) {
            if (!KC_MovePending) { KC_MovePending = true; KC_MoveStart = mouse; }
            Vector2 moved = Vector2Subtract(mouse, KC_MoveStart);
            if (Vector2Length(moved) > KC_UNDOCK_PX) {
                // Undocked: a floating window, a bit smaller, under the mouse
                placement->docked   = false;
                window->shape       = (Rectangle){ slots[i].x + moved.x, slots[i].y + moved.y,
                                                   fminf(slots[i].width, APP.limits.width * 0.6f), fminf(slots[i].height, APP.limits.height * 0.7f) };
                if (window->shape.x + 40 > mouse.x) window->shape.x = mouse.x - 40;
                KC_MovePending      = false;
                APP.moving_window   = window->id;
            } else {
                window->shape = slots[i];
            }
        }
        if (docked[i] && held && action == EGUI_WindowAction_Resizing) {
            // Resizing a docked window moves the splits
            if (i == EKC_Win_Explorer) APP.workspace.explorer_width = window->shape.width / APP.limits.width;
            if (i == EKC_Win_Editor && docked[EKC_Win_Terminal]) {
                float column = slots[EKC_Win_Editor].height + slots[EKC_Win_Terminal].height + KC_GAP;
                APP.workspace.terminal_height = 1 - (window->shape.height + KC_GAP) / column;
            }
            if (i == EKC_Win_Editor && docked[EKC_Win_Explorer])
                APP.workspace.explorer_width = (APP.limits.width - window->shape.width - KC_GAP) / APP.limits.width;
            APP.workspace.explorer_width  = Clamp(APP.workspace.explorer_width, 0.1f, 0.7f);
            APP.workspace.terminal_height = Clamp(APP.workspace.terminal_height, 0.1f, 0.85f);
        }
        if (!placement->docked) {
            if (held && action == EGUI_WindowAction_Moving) APP.moving_window = window->id;
            placement->x        = window->shape.x;
            placement->y        = window->shape.y;
            placement->width    = window->shape.width;
            placement->height   = window->shape.height;
        }
    }
    if (action != EGUI_WindowAction_Moving) {
        KC_MovePending = false;
        if (APP.moving_window != 0) {
            EKC_Win win = (EKC_Win)(APP.moving_window - 1);
            if (CheckCollisionPointRec(mouse, KC_DeskDropBox(win)) && !KC_ShiftDown()) {
                APP.workspace.windows[win].docked = true;
                KC_AppStatus(false, "Docked %s", KC_WIN_TITLES[win]);
            }
            APP.moving_window = 0;
        }
    }
}

static void KC_DeskDropTarget(void)
{
    if (APP.moving_window == 0) return;
    EKC_Win win = (EKC_Win)(APP.moving_window - 1);
    Rectangle box = KC_DeskDropBox(win);
    bool over = CheckCollisionPointRec(GUI_CTX.temp->cursor_current, box) && !KC_ShiftDown();
    GUI_ThemeColors colors = GUI_GetThemeColors(EGUI_ThemeColor_Green);
    DrawRectangleRec(box, ColorAlpha(colors.bg_color_2, over ? 0.9f : 0.45f));
    GUI_DrawBorders(box, colors.bg_color_3, colors.bg_color_0, 2, false);
    const char *label = over ? "Release to dock" : TextFormat("Dock %s", KC_WIN_TITLES[win]);
    Vector2 size = GUI_MeasureAdjustedText(label, GUI_GetFont());
    GUI_DrawAdjustedTextEx(label, (Vector2){ box.x + (box.width - size.x) / 2, GUI_TextCenterY(box, GUI_GetFont()) },
        colors.tx_color_0, 1, GUI_GetFont());
}

static bool KC_DeskMouseOverWindow(Vector2 mouse)
{
    for (int z = 0; z < GUI_CountWindows(); z++) {
        GUI_Window *window = GUI_GetWindowByZindex(z);
        if (window != NULL && !window->minimized && CheckCollisionPointRec(mouse, window->shape)) return true;
    }
    return false;
}

// The gaps between docked windows move the splits
static void KC_DeskSplitters(void)
{
    Rectangle slots[EKC_Win_Count];
    bool docked[EKC_Win_Count];
    KC_DeskCurrentSlots(slots, docked);
    Vector2 mouse = GUI_CTX.temp->cursor_current;
    bool right_docked = docked[EKC_Win_Editor] || docked[EKC_Win_Terminal];
    Rectangle split_x = { slots[EKC_Win_Explorer].x + slots[EKC_Win_Explorer].width - 2, APP.limits.y, KC_GAP + 4, APP.limits.height };
    Rectangle split_y = { slots[EKC_Win_Editor].x, slots[EKC_Win_Editor].y + slots[EKC_Win_Editor].height - 2,
                          slots[EKC_Win_Editor].width, KC_GAP + 4 };
    bool has_x = docked[EKC_Win_Explorer] && right_docked;
    bool has_y = docked[EKC_Win_Editor] && docked[EKC_Win_Terminal];
    bool free_mouse = GUI_CTX.temp->window_current_action == EGUI_WindowAction_None && !KC_DeskMouseOverWindow(mouse);
    bool over_x = has_x && free_mouse && CheckCollisionPointRec(mouse, split_x);
    bool over_y = has_y && free_mouse && CheckCollisionPointRec(mouse, split_y);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && (over_x || over_y)) APP.drag = over_x ? EKC_Drag_SplitX : EKC_Drag_SplitY;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && (APP.drag == EKC_Drag_SplitX || APP.drag == EKC_Drag_SplitY)) APP.drag = EKC_Drag_None;
    if (APP.drag == EKC_Drag_SplitX)
        APP.workspace.explorer_width = Clamp((mouse.x - APP.limits.x) / APP.limits.width, 0.1f, 0.7f);
    if (APP.drag == EKC_Drag_SplitY) {
        float top = slots[EKC_Win_Editor].y, column = slots[EKC_Win_Editor].height + slots[EKC_Win_Terminal].height + KC_GAP;
        APP.workspace.terminal_height = Clamp(1 - (mouse.y - top) / column, 0.1f, 0.85f);
    }
    if (over_x || over_y || APP.drag == EKC_Drag_SplitX || APP.drag == EKC_Drag_SplitY) {
        GUI_CTX.temp->cursor            = EGUI_Cursor_Resize;
        GUI_CTX.temp->cursor_over_gui   = true;
        Color grip = GUI_GetThemeColors(EGUI_ThemeColor_Gray).bg_color_3;
        if (has_x) DrawRectangleRec((Rectangle){ split_x.x + 2, split_x.y, KC_GAP, split_x.height }, grip);
        if (has_y) DrawRectangleRec((Rectangle){ split_y.x, split_y.y + 2, split_y.width, KC_GAP }, grip);
    }
}

void KC_DeskAfterWindows(void)
{
    KC_DeskTrackWindows();
    KC_DeskSplitters();
    KC_DeskDropTarget();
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

static void KC_DeskDockAll(void)
{
    for (int i = 0; i < EKC_Win_Count; i++) {
        APP.workspace.windows[i].docked = true;
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        if (window == NULL) KC_DeskOpenWindow(i);
        else {
            if (window->maximized) GUI_UnmaximizeWindow(window->id);
            GUI_RestoreWindow(window->id);
        }
    }
    KC_AppStatus(false, "All windows docked");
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
    GUI_GridReset((Rectangle){ 2, 2, (float)GetScreenWidth() - 4, KC_TOP_H - 4 });
    GUI_GridForCols(16, KC_TOP_H - 4);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Projects", NULL)) KC_DeskOpenLauncher(true);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL)) KC_AppSaveDoc(APP.doc_selected);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save all", NULL)) KC_AppSaveAll();
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Abstractica), "Build F7", NULL) && project) KC_AppRunCommand(EKC_Cmd_Build);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Abstractica), "Run F5", NULL) && project) KC_AppRunCommand(EKC_Cmd_Run);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Abstractica), "Test F6", NULL) && project) KC_AppRunCommand(EKC_Cmd_Test);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Stop", NULL)) KC_AppStop();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Commands", NULL)) KC_DeskCommandsFile();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Shell", NULL)) KC_AppNewTerminal("shell", NULL);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Claude", NULL)) KC_TerminalStartClaude(NULL);
    for (int i = 0; i < EKC_Win_Count; i++) {
        EGUI_ThemeColor color = KC_DeskVisible(i) ? EGUI_ThemeColor_Gray : EGUI_ThemeColor_Red;
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), color), KC_WIN_TITLES[i], NULL)) KC_DeskToggleWindow(i);
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Dock all", NULL)) KC_DeskDockAll();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Text -", NULL)) KC_DeskSetScale(APP.mono.scale - 1);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Text +", NULL)) KC_DeskSetScale(APP.mono.scale + 1);

    // Status: the last message, the last command, memory
    GUI_GridReset((Rectangle){ 2, (float)GetScreenHeight() - KC_BOTTOM_H + 2, (float)GetScreenWidth() - 4, KC_BOTTOM_H - 4 });
    GUI_GridForCols(8, KC_BOTTOM_H - 4);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextXn(5), APP.status_error ? EGUI_ThemeColor_Red : EGUI_ThemeColor_Gray), APP.status);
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
        KC_DeskBeforeWindows();
        BeginTextureMode(state->buffer);
            ClearBackground(GUI_GetThemeColors(EGUI_ThemeColor_Gray).bg_color_0);
            GUI_BeginDraw(EGUI_Cursor_Default);
                GUI_UpdateAndDrawWindows(APP.limits);
                KC_DeskAfterWindows();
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
