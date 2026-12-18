// The real IDE, frame by frame, with scripted mouse and keyboard (ImKairos's
// tests/input.h: raylib's input functions are wrapped at link time). A real
// shell runs in the terminal and real files are edited, in /tmp.
#define IDE_SYNTAX_HL 0
#define IMPLEMENT_ALL 1
#define GUI_SHADOWS   0     // Flat windows and menus: no shadows
#define GUI_BORDERS   0     // and no outline around windows
#define STB_TRUETYPE_IMPLEMENTATION
#include "3rd/stb_truetype.h"
#include "_keyboard_input.h"     // Before ImKairos: the input of the on-screen keyboard
#include "global.h"
#include "gui.h"
#include "tests/input.h"

#include "_wallpaper.h"
#include "_script.h"

// A gamepad, scripted as the rest of the input: there or not, its R1 this frame
static bool TEST_PAD, TEST_PAD_R1;
bool __wrap_IsGamepadAvailable(int gamepad)                 { return TEST_PAD && gamepad == 0; }
bool __wrap_IsGamepadButtonPressed(int gamepad, int button) { return TEST_PAD && gamepad == 0 && TEST_PAD_R1 && button == GAMEPAD_BUTTON_RIGHT_TRIGGER_1; }

// Input functions the IDE uses beyond the ones tests/input.h wraps
bool __wrap_IsMouseButtonReleased(int button)   { (void)button; return false; }

// The rectangles drawing was cut to, since the count was last set to 0
static Rectangle    TEST_SCISSORS[256];
static int          TEST_SCISSOR_COUNT;
void __real_BeginScissorMode(int x, int y, int width, int height);
void __wrap_BeginScissorMode(int x, int y, int width, int height)
{
    if (TEST_SCISSOR_COUNT < 256) TEST_SCISSORS[TEST_SCISSOR_COUNT++] = (Rectangle){ (float)x, (float)y, (float)width, (float)height };
    __real_BeginScissorMode(x, y, width, height);
}

// Nobody sees the frames of a headless run: they are drawn, not shown. The
// swap was a third of the time of every frame; TEST_VISIBLE=1 shows them
void __real_EndDrawing(void);
void __wrap_EndDrawing(void)
{
    static int visible = -1;
    if (visible < 0) visible = getenv("TEST_VISIBLE") != NULL && getenv("TEST_VISIBLE")[0] != '\0';
    if (visible) { __real_EndDrawing(); return; }
    rlDrawRenderBatchActive();
    PollInputEvents();
}

// Some drawing was cut to the inside of `area` (a scrolled text, say), not to the window around it
static bool CutTo(Rectangle area)
{
    for (int i = 0; i < TEST_SCISSOR_COUNT; i++) {
        Rectangle cut = TEST_SCISSORS[i];
        if (fabsf(cut.x - area.x) < 2 && fabsf(cut.y - area.y) < 2 && fabsf(cut.width - area.width) < 2 && fabsf(cut.height - area.height) < 2) return true;
    }
    return false;
}

static GUI_State    gui_state;
static GUI_Setup    gui_setup;
static GUI_Temp     gui_temp;
static char         base[256], project[512];

static void Frames(int count)
{
    for (int i = 0; i < count; i++) {
        KC_AppPoll(GetTime());
        KC_DeskFrame(&gui_state, true);
        TEST_EndFrame();
    }
}

static void Frame(void) { Frames(1); }

// The IDE runs on the tests' clock (tests/input.h: GetTime advances 1/60 s a
// frame, frames do not wait for 60 FPS); real processes and the disk need the
// real one
static double RealTime(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

// Frames for `seconds` of real time, at least `seconds` of the tests' clock
static void FramesFor(double seconds)
{
    double end = RealTime() + seconds, clock_end = GetTime() + seconds;
    while (RealTime() < end || GetTime() < clock_end) Frame();
}

static Vector2 Center(Rectangle shape)
{
    return (Vector2){ shape.x + shape.width / 2, shape.y + shape.height / 2 };
}

static void WriteFile(const char *relative, const char *text)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", project, relative);
    FILE *file = fopen(path, "w");
    fputs(text, file);
    fclose(file);
}

static void ReadFile(const char *relative, char *out, size_t cap)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", project, relative);
    FILE *file = fopen(path, "r");
    size_t n = file ? fread(out, 1, cap - 1, file) : 0;
    out[n] = '\0';
    if (file) fclose(file);
}

static void Click(Rectangle button);

// Clicks the explorer row with this name
static bool ClickRow(const char *name)
{
    float rh = APP.mono.ch + 4;
    for (int i = 0; i < APP.explorer.count; i++) {
        if (strcmp(APP.explorer.rows[i].name, name) != 0) continue;
        TEST_Click((Vector2){ APP.shape_tree.x + 40, APP.shape_tree.y + i * rh - APP.explorer_scroll + rh / 2 });
        Frame();
        return true;
    }
    return false;
}

static void Press(int modifier, int key)
{
    if (modifier) TEST_HoldKey(modifier);
    TEST_Key(key);
    Frame();
    TEST_ReleaseKeys();
}

// Frames until the selected terminal shows `text` (or `seconds` pass)
static bool WaitTerminal(const char *text, double seconds)
{
    static char screen[1 << 16];
    double end = RealTime() + seconds;
    do {
        Frame();
        KC_Terminal *term = KC_AppSelectedTerminal();
        if (term == NULL) return false;
        KC_TermText(term, -term->sb_count, 0, term->rows - 1, term->cols - 1, screen, sizeof(screen));
        if (strstr(screen, text) != NULL) return true;
    } while (RealTime() < end);
    return false;
}

// The welcome first; a click on Files shows the tree
static void TestHomeTab(void)
{
    TEST_Expect("the Project window starts in Home", APP.project_tab == EKC_ProjectTab_Home && APP.shape_tree.width == 0);
    Rectangle tab = APP.shape_project_tabs;
    tab.x += GUI_TabWidth(&(GUI_Tab){ .label = "Home" }, tab.height, GUI_GetFont());
    tab.width = 20;
    Click(tab);
    TEST_Expect("a click on Files shows the tree", APP.project_tab == EKC_ProjectTab_Files && APP.shape_tree.width > 0);
    // Without a project, what to do is told in Files and Git, never in Home
    char project[KC_PATH_MAX];
    snprintf(project, sizeof(project), "%s", APP.project);
    KC_AppCloseProject();
    Frames(2);
    TEST_Expect("Files without a ship tells what to do", APP.shape_no_ship.width > 0);
    APP.project_tab = EKC_ProjectTab_Git; Frames(2);
    TEST_Expect("Git without a ship tells what to do", APP.shape_no_ship.width > 0);
    APP.project_tab = EKC_ProjectTab_Home; Frames(2);
    TEST_Expect("Home without a ship shows only its picture", APP.shape_no_ship.width == 0);
    APP.project_tab = EKC_ProjectTab_Files;
    TEST_Expect("the project opens again", KC_AppOpenProject(project));
    Frames(2);
}

// File, its dropdown, then its item on this row: 0 New ship, 1 Talk to
// commander, 2 Recent..., 3 Build and restart, 4 Exit
static void FileItem(int row)
{
    Click((Rectangle){ 0, 0, KC_MENU_BUTTON_W, KC_MENU_H });
    Click((Rectangle){ 0, KC_MENU_H + row * KC_ROW_H, KC_MENU_W, KC_ROW_H });
}

// File > Recent... opens a small window with the recent projects: a click on
// one opens it; Open another... the folder browser
static bool RecentOpen(void)
{
    GUI_Window *window = GUI_GetWindow(KC_RECENT_ID);
    return window != NULL && !window->minimized;
}

static void TestRecentWindow(void)
{
    char other[600];
    snprintf(other, sizeof(other), "%s/other", base);
    mkdir(other, 0755);
    TEST_Expect("another project opens", KC_AppOpenProject(other));
    Frames(2);
    FileItem(2); Frames(2);
    int row = -1;
    for (int i = 0; i < APP.history.count; i++)
        if (strcmp(APP.history.items[i].path, project) == 0) row = i;
    TEST_Expect("File > Recent... opens its window, the first project in it", RecentOpen() && row >= 0 && KC_RecentRows[row].width > 0);
    TEST_Expect("the dropdown closes: a window", !GUI_OverlayOpenedBy(&KC_MenuFileOwner));
    Click(KC_RecentRows[row]); Frames(2);
    TEST_Expect("a click on it opens it, the window closes", strcmp(APP.project, project) == 0 && !RecentOpen());
    FileItem(2); Frames(2);
    Click(KC_RecentAnother); Frames(2);
    GUI_Window *launcher = GUI_GetWindow(KC_LAUNCHER_ID);
    TEST_Expect("Open another... brings the folder browser", !RecentOpen() && launcher != NULL && !launcher->minimized);
    GUI_MinimizeWindow(KC_LAUNCHER_ID); KC_LauncherFor(false); Frames(2);
}

static void TestExplorerOpensFile(void)
{
    TEST_Expect("explorer lists src", ClickRow("src"));
    TEST_Expect("src expanded", KC_ExplorerIsOpen(&APP.explorer, APP.explorer.rows[0].path));
    TEST_Expect("a.c listed", ClickRow("a.c"));
    TEST_Expect("a.c opened in the editor", APP.doc_count == 1 && strstr(APP.docs[0].path, "/src/a.c") != NULL);
    Frame();
}

static void TestEditorTyping(void)
{
    GUI_Document *doc = &APP.docs[0];
    // Right of the first line's end, past the gutter: the caret at its end
    TEST_Click((Vector2){ APP.shape_text.x + APP.shape_text.width / 2, APP.shape_text.y + 8 });
    Frame();
    TEST_Expect("editor has the focus", KC_EditorFocused() && GUI_IsFocused(doc));
    TEST_Key(KEY_END);      Frame();
    TEST_Type("x");         Frame();
    TEST_Key(KEY_ENTER);    Frame();
    TEST_Type("y");         Frame();
    TEST_ExpectString("typed into the document", doc->text, "int a;x\ny\n");
    TEST_Expect("document is dirty", doc->dirty);
    Press(KEY_LEFT_CONTROL, KEY_Z);
    TEST_ExpectString("Ctrl+Z undoes the last edit", doc->text, "int a;x\n\n");
    Press(KEY_LEFT_CONTROL, KEY_Y);
    TEST_ExpectString("Ctrl+Y redoes it", doc->text, "int a;x\ny\n");
    // Select the line with Shift+Home, copy, paste at the end
    TEST_HoldKey(KEY_LEFT_SHIFT); TEST_Key(KEY_HOME); Frame(); TEST_ReleaseKeys();
    Press(KEY_LEFT_CONTROL, KEY_C);
    TEST_ExpectString("Ctrl+C copies the selection", TEST_IN.clipboard, "y");
    TEST_Key(KEY_END); Frame();
    Press(KEY_LEFT_CONTROL, KEY_V);
    TEST_ExpectString("Ctrl+V pastes", doc->text, "int a;x\nyy\n");
    Press(KEY_LEFT_CONTROL, KEY_S);
    char disk[256];
    ReadFile("src/a.c", disk, sizeof(disk));
    TEST_ExpectString("Ctrl+S saves to disk", disk, "int a;x\nyy\n");
    TEST_Expect("document is clean after saving", !doc->dirty);
}

// Kairos Commander's part around GUI_FileEditor: Ctrl+F opens the find bar,
// Enter finds, the matches show, Escape gives the keyboard back; Text +
// zooms the document's text
static void TestEditorFind(void)
{
    GUI_Document *doc = &APP.docs[0];
    Press(KEY_LEFT_CONTROL, KEY_F);
    Frame();
    TEST_Expect("Ctrl+F in the editor opens the find bar", APP.find_open && GUI_IsFocused(APP.find_text));
    TEST_Type("yy");        Frame();
    TEST_Key(KEY_ENTER);    Frame();
    char *found = GUI_DocCopySelection(doc);
    TEST_ExpectString("Enter selects the match", found ? found : "", "yy");
    free(found);
    TEST_Expect("the matches show in the editor", doc->show_matches && strcmp(doc->find, "yy") == 0);
    TEST_Key(KEY_ESCAPE);   Frame();
    Frame();
    TEST_Expect("Escape closes it and gives the editor the keyboard", !APP.find_open && GUI_IsFocused(doc) && !doc->show_matches);
    Press(KEY_LEFT_CONTROL, KEY_EQUAL);
    Frame();
    TEST_Expect("Text + zooms the editor's text", APP.mono.scale == 1.5f && doc->zoom == 1.5f);
    TEST_Expect("1.5x has its own glyphs, the same characters", IsFontValid(APP.mono.font_half) && APP.mono.font_half.glyphCount == APP.mono.font.glyphCount
        && APP.mono.font_half.glyphs[APP.mono.glyph[0x2588]].value == 0x2588);
    Press(KEY_LEFT_CONTROL, KEY_MINUS);
    Frame();
    TEST_Expect("Text - back", doc->zoom == 1);
}

static void TestExternalChange(void)
{
    WriteFile("src/a.c", "int changed_by_claude;\n");
    double end = RealTime() + 3;
    while (RealTime() < end && strstr(APP.docs[0].text, "claude") == NULL) Frame();
    TEST_ExpectString("a clean document follows the disk", APP.docs[0].text, "int changed_by_claude;\n");
}

static void TestTerminal(void)
{
    TEST_Expect("a shell runs in the project", APP.term_count == 1 && KC_AppSelectedTerminal()->running);
    TEST_Click(Center(APP.shape_screen));
    Frame();
    TEST_Expect("terminal has the focus", KC_AppTerminalFocused());
    TEST_Type("echo kc-$((6*7)); pwd");
    TEST_Key(KEY_ENTER);
    Frame();
    TEST_Expect("typed command runs", WaitTerminal("kc-42", 5));
    TEST_Expect("in the project directory", WaitTerminal(project, 1));
    // Ctrl+C interrupts the running command, the shell stays
    TEST_Type("sleep 30");
    TEST_Key(KEY_ENTER);
    Frame();
    // Ctrl+C once sleep is the foreground program, not the shell
    KC_Terminal *shell = KC_AppSelectedTerminal();
    for (double until = RealTime() + 5; tcgetpgrp(shell->fd) == shell->pid && RealTime() < until;) Frame();
    Press(KEY_LEFT_CONTROL, KEY_C);
    TEST_Type("echo after-$((1+1))");
    TEST_Key(KEY_ENTER);
    Frame();
    TEST_Expect("Ctrl+C reached the program", WaitTerminal("after-2", 5));
    TEST_Expect("the shell is still running", KC_AppSelectedTerminal()->running);
    // Ctrl+S goes to the terminal, not to the editor's save
    APP.docs[0].dirty = true;
    Press(KEY_LEFT_CONTROL, KEY_S);
    TEST_Expect("Ctrl+S in a terminal does not save", APP.docs[0].dirty);
    APP.docs[0].dirty = false;
}

static void TestCommands(void)
{
    WriteFile(".kairos-commander.ini", "[commands]\nbuild = echo building; exit 3\ntest = echo testing-ok\n");
    KC_CommandsLoad(APP.project, &APP.commands);
    Press(0, KEY_F7);
    TEST_Expect("F7 runs the build in its own tab", WaitTerminal("building", 5));
    double end = RealTime() + 3;
    while (RealTime() < end && APP.command_ended == 0) Frame();
    TEST_Expect("the build's exit status is reported", APP.command_ended > 0 && APP.status_error && strstr(APP.status, "exit 3") != NULL);
    Press(0, KEY_F6);
    TEST_Expect("F6 runs the tests", WaitTerminal("testing-ok", 5));
    TEST_Expect("two command tabs and the shell", APP.term_count == 3);
}

// Drags a window's title from `start` to `end` in a few frames and drops it
static void DragTitle(Vector2 start, Vector2 end)
{
    TEST_IN.mouse = start;              // The mouse gets there first, and
    Frames(40);                         // not a double click (maximizes)
    TEST_Click(start); Frame();
    for (int i = 1; i <= 6; i++) {
        TEST_Drag(Vector2Lerp(start, end, i / 6.0f));
        Frame();
    }
    TEST_Release(); Frame(); Frame();
}

static Vector2 TitlePoint(EKC_Win win)
{
    Rectangle title = GUI_GetWindowTitle(GUI_GetWindow(KC_WIN_ID(win))->shape);
    return (Vector2){ title.x + 60, title.y + title.height / 2 };
}

static Vector2 SlotTarget(int slot)
{
    return Center(GUI_GetDockSlotTarget(GUI_GetDockSlotShape(slot, APP.limits)));
}

// The IDE's own tests: the explorer, the editor and the terminal docked
// side by side (a built-in layout), the orbit away
static void DockIDE(void)
{
    GUI_SetDockLayout(EGUI_DockLayout_LeftMain);
    for (int i = 0; i < EKC_Win_Count; i++) {
        if (GUI_GetWindow(KC_WIN_ID(i)) == NULL) KC_DeskOpenWindow(i);
        GUI_RestoreWindow(KC_WIN_ID(i));
        GUI_DockWindow(KC_WIN_ID(i), i);
    }
    if (GUI_GetWindow(KC_ORBIT_ID) != NULL) GUI_MinimizeWindow(KC_ORBIT_ID);
}

// The desk: two cockpit columns, the orbit over the project at the right;
// windows dock on the slots' targets, the edges resize the columns
static void TestDocking(void)
{
    KC_DeskSetupLayout();
    KC_DeskDockAll(); Frame();
    GUI_Window *explorer = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
    GUI_Window *editor   = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
    TEST_Expect("the orbit is docked at the top right", GUI_GetDockedWindow(KC_SLOT_ORBIT) == KC_ORBIT_ID);
    TEST_Expect("the project under it", GUI_GetDockedWindow(KC_SLOT_FOLDER) == explorer->id);
    Rectangle orbit = GUI_GetDockSlotShape(KC_SLOT_ORBIT, APP.limits), folder = GUI_GetDockSlotShape(KC_SLOT_FOLDER, APP.limits);
    Rectangle a = GUI_GetDockSlotShape(KC_SLOT_AGENT_A, APP.limits), b = GUI_GetDockSlotShape(KC_SLOT_AGENT_B, APP.limits);
    TEST_Expect("three columns: two cockpits, then the orbit", a.x < b.x && b.x < orbit.x && orbit.x == folder.x && orbit.y < folder.y);
    TEST_Expect("the editor floats over them", !editor->docked);

    // A window dropped on a slot's target docks there; dragged away it floats
    GUI_RestoreWindow(editor->id); GUI_RaiseWindow(editor->id); Frame();
    Vector2 start = TitlePoint(EKC_Win_Editor);
    DragTitle(start, SlotTarget(KC_SLOT_AGENT_B));
    TEST_Expect("dropping the editor on a column docks it", editor->docked && editor->dock_slot == KC_SLOT_AGENT_B);
    Frame();
    float margin = floorf(fmaxf(8, APP.limits.width * KC_DESK_MARGIN));
    TEST_Expect("alone in the cockpit columns it takes the width of both, the land around it",
        fabsf(editor->shape.x - a.x - margin) <= 1 && fabsf(orbit.x - margin - (editor->shape.x + editor->shape.width)) <= 1
        && editor->shape.y >= a.y + margin / 2 - 1 && editor->shape.y + editor->shape.height <= a.y + a.height - margin / 2 + 1);
    DragTitle(TitlePoint(EKC_Win_Editor), (Vector2){ b.x + 40, b.y + 300 });
    TEST_Expect("dragging its title undocks it", !editor->docked);
    GUI_MinimizeWindow(editor->id); Frame();

    // The edge left of the right column resizes it, into the settings
    float before = APP.settings.side_width;
    Vector2 edge = { orbit.x, folder.y + 100 };
    TEST_IN.mouse = edge; Frame();
    TEST_Click(edge); Frame();
    TEST_Drag((Vector2){ edge.x - 150, edge.y }); Frame(); Frame();
    TEST_Release(); Frame();
    TEST_Expect("dragging the edge widens the right column", APP.settings.side_width > before + 0.05f);
    TEST_Expect("the project is still docked", explorer->docked && explorer->dock_slot == KC_SLOT_FOLDER);
    GUI_DockWindow(editor->id, KC_SLOT_AGENT_A);
    KC_DeskResetLayout(); Frames(2);
    TEST_Expect("Reset layout: the columns as at first", fabsf(APP.settings.side_width - KC_SIDE_WIDTH) < 0.01f
        && fabsf(APP.settings.agents_split - KC_AGENTS_SPLIT) < 0.01f && fabsf(APP.settings.orbit_height - KC_ORBIT_HEIGHT) < 0.01f);
    TEST_Expect("and only the desk docked", !editor->docked && GUI_GetDockedWindow(KC_SLOT_ORBIT) == KC_ORBIT_ID && explorer->dock_slot == KC_SLOT_FOLDER);
    const Rectangle *rects = GUI_CTX.state->dock_rects;
    TEST_Expect("the two cockpits the same width, the right column narrower",
        fabsf(rects[KC_SLOT_AGENT_A].width - rects[KC_SLOT_AGENT_B].width) < 0.001f
        && rects[KC_SLOT_ORBIT].width < rects[KC_SLOT_AGENT_A].width);
    if (GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal)) == NULL) KC_DeskOpenWindow(EKC_Win_Terminal);
    GUI_Window *terminal = GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal));
    GUI_RestoreWindow(editor->id); GUI_RestoreWindow(terminal->id);
    GUI_DockWindow(editor->id, KC_SLOT_AGENT_A); GUI_DockWindow(terminal->id, KC_SLOT_AGENT_B); Frame();
    TEST_Expect("two cockpit windows: half of the two columns each",
        fabsf(editor->shape.width - terminal->shape.width) <= 1 && editor->shape.x + editor->shape.width == terminal->shape.x);
    float half = editor->shape.width;
    GUI_MinimizeWindow(terminal->id); Frame();
    TEST_Expect("the other minimized: the first takes both columns, but its margins", fabsf(editor->shape.width - (2 * half - 2 * margin)) <= 2);
    Vector2 right_edge = { orbit.x, orbit.y + 200 };
    TEST_IN.mouse = right_edge; Frame();
    TEST_Expect("the right column's edge still drags", GUI_CTX.temp->dock_split_at > 0);
    GUI_RestoreWindow(terminal->id); Frame();
    TEST_Expect("and both back at half", fabsf(editor->shape.width - half) <= 1 && fabsf(APP.settings.agents_split - KC_AGENTS_SPLIT) < 0.01f);
    GUI_UndockWindow(editor->id); GUI_UndockWindow(terminal->id);
    GUI_MinimizeWindow(editor->id); GUI_MinimizeWindow(terminal->id); Frame();

    // Without a window on screen the dock is not there: its edge neither
    // shows nor takes the click
    for (int i = 0; i < GUI_MAX_OPEN_WINS; i++)
        if (gui_state.window_s[i].id != 0 && !gui_state.window_s[i].minimized) GUI_MinimizeWindow(gui_state.window_s[i].id);
    orbit   = GUI_GetDockSlotShape(KC_SLOT_ORBIT, APP.limits);
    edge    = (Vector2){ orbit.x, orbit.y + 200 };
    before  = APP.settings.side_width;
    TEST_IN.mouse = edge; Frame();
    TEST_Expect("no window: the edge does not show", gui_temp.dock_split_at < 0);
    TEST_Click(edge); Frame();
    TEST_Drag((Vector2){ edge.x - 150, edge.y }); Frame(); Frame();
    TEST_Release(); Frame();
    TEST_Expect("no window: the edge does not resize", APP.settings.side_width == before);
    TEST_Expect("no window: the layout is kept", gui_state.dock_layout == EGUI_DockLayout_Custom);
    KC_DeskDockAll(); Frame();
    TEST_Expect("the desk comes back", !explorer->minimized && GUI_GetDockedWindow(KC_SLOT_ORBIT) == KC_ORBIT_ID);
}

// A window minimized from its menu goes to the tray at the bottom, over the
// windows, which leave it room; a click on its button brings it back up. The
// IDE's own minimizes (a dialog closed, a cockpit away) do not go there
static void TestTray(void)
{
    GUI_Window *editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
    GUI_RestoreWindow(editor->id); GUI_RaiseWindow(editor->id); Frames(2);
    float height = APP.limits.height;
    TEST_Expect("no window in the tray at first", KC_DeskTrayCount() == 0);
    Rectangle arrow = GUI_GetWindowButton(editor->shape, EGUI_WindowButton_Menu);
    Click(arrow);
    Click((Rectangle){ arrow.x + arrow.width - 20, arrow.y + arrow.height, 10, GUI_LineControlHeight(GUI_GetFont()) });
    Frame();
    Rectangle button = KC_DeskTrayButton(editor->id);
    TEST_Expect("Minimize in its menu: the editor goes to the tray", editor->minimized && KC_DeskTrayCount() == 1 && button.width > 0);
    TEST_Expect("its button at the very bottom", button.y + button.height <= GetScreenHeight() && button.y >= GetScreenHeight() - KC_TRAY_H);
    TEST_Expect("the windows leave it room", APP.limits.height == height - KC_TRAY_H);
    GUI_MinimizeWindow(KC_ORBIT_ID); Frame();
    TEST_Expect("a window the IDE minimizes does not go there", KC_DeskTrayCount() == 1);
    GUI_RestoreWindow(KC_ORBIT_ID); GUI_RaiseWindow(editor->id); GUI_MinimizeWindow(editor->id); Frame();
    Click(button);
    TEST_Expect("a click on its button: up again, in front", !editor->minimized && GUI_GetWindowZ(editor->id) == 0);
    TEST_Expect("and the tray empty, the room back", KC_DeskTrayCount() == 0 && APP.limits.height == height);
}

// Writes a hook event into the session's events directory, as Claude Code's
// hook does (a temporary name, then the final one)
static void HookEvent(KC_Session *session, const char *json)
{
    static int sequence;
    char directory[KC_PATH_MAX], path[KC_PATH_MAX + 64], final[KC_PATH_MAX + 64];
    KC_SessionEventsDir(session, directory, sizeof(directory));
    snprintf(path, sizeof(path), "%s/.e.test", directory);
    snprintf(final, sizeof(final), "%s/%019d-1.json", directory, ++sequence);
    FILE *file = fopen(path, "w");
    fputs(json, file);
    fclose(file);
    rename(path, final);
}

// Writes the status line's JSON where its command does
static void StatusLine(KC_Session *session, const char *json)
{
    char name[96], path[KC_PATH_MAX], temporary[KC_PATH_MAX + 8];
    snprintf(name, sizeof(name), "sessions/%s/status.json", session->id);
    KC_ConfigPath(name, path, sizeof(path));
    snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    FILE *file = fopen(temporary, "w");
    fputs(json, file);
    fclose(file);
    rename(temporary, path);
}

// Writes its tasks.md, as its Claude Code does
static void WriteTasks(KC_Session *session, const char *text)
{
    char name[96], path[KC_PATH_MAX];
    snprintf(name, sizeof(name), "sessions/%s/tasks.md", session->id);
    KC_ConfigPath(name, path, sizeof(path));
    FILE *file = fopen(path, "w");
    fputs(text, file);
    fclose(file);
}

static bool LimitAtReset(void)  { return APP.sessions[0].limit_hours.known && APP.sessions[0].limit_hours.used == 100; }

static bool WaitFor(bool (*condition)(void), double seconds)
{
    double end = RealTime() + seconds;
    while (!condition() && RealTime() < end) Frame();
    return condition();
}

static bool ShipReady(void)    { return APP.session_count == 1 && APP.sessions[0].term >= 0; }
static bool ShipWorking(void)  { return APP.sessions[0].state == EKC_Ship_Working && APP.sessions[0].task_count == 2; }
static bool PlanKnown(void)    { return KC_PlanSource() != NULL; }
static bool TasksReported(void) { return APP.sessions[0].task_count == 6; }
static bool ShipAsks(void)     { return APP.sessions[0].state == EKC_Ship_Permission; }
static bool ShipBuildDone(void)   { KC_Terminal *t = KC_ShipCommandTerm(&APP.sessions[0], EKC_Cmd_Build); return t != NULL && !t->running; }
static bool ShipRunStopped(void)  { KC_Terminal *t = KC_ShipCommandTerm(&APP.sessions[0], EKC_Cmd_Run); return t != NULL && !t->running; }
static bool ShipAnswered(void)    { return APP.sessions[0].message_count > 0 && strstr(APP.sessions[0].messages[APP.sessions[0].message_count - 1].text, "look.png") != NULL; }
static bool OutboxEmpty(void)  { return APP.sessions[0].outbox_state == EKC_Outbox_Empty; }
static bool OutboxSent(void)   { return APP.sessions[0].outbox_state == EKC_Outbox_Sent; }
static bool ShipIdle(void)     { return APP.sessions[0].state == EKC_Ship_Waiting; }
static bool ShipOutOfHangar(void) { return !APP.sessions[0].hangar; }
static bool DocsTitled(void)   { return strcmp(APP.sessions[APP.session_count - 1].name, "The docs, written") == 0; }
static bool ShipRenamed(void)  { return strcmp(APP.sessions[0].name, "repo") != 0; }
static bool WorktreeOpen(void) { return APP.project_open && strcmp(APP.project, APP.sessions[0].dir) == 0; }

// The Claude Code stand-in's screen (cat: it shows what it is sent)
static bool ClaudeShows(const char *text, double seconds)
{
    static char screen[1 << 16];
    double end = RealTime() + seconds;
    do {
        Frame();
        KC_Terminal *term = &APP.terms[APP.sessions[0].term];
        KC_TermText(term, -term->sb_count, 0, term->rows - 1, term->cols - 1, screen, sizeof(screen));
        if (strstr(screen, text) != NULL) return true;
    } while (RealTime() < end);
    return false;
}

static bool GitRead(void)      { return KC_GIT.log.loaded && strcmp(KC_GIT.dir, APP.project) == 0; }
static bool DiffTwoFiles(void) { return KC_DIFF.loaded && KC_DIFF.diff.file_count == 2; }
static bool DiffThreeFiles(void) { return KC_DIFF.loaded && KC_DIFF.diff.file_count == 3; }

// The Project window's Git tab: the branch, its commits, and a click on one
// shows what it changed in the Diff window, file by file
static void TestGitTab(KC_Session *session)
{
    char command[2048];
    snprintf(command, sizeof(command), "cd '%s' && echo 'int more;' >> main.c && echo new > new.txt && git add main.c new.txt && git commit -qm 'feat: of the ship' && echo 'int pending;' >> main.c", session->dir);
    TEST_Expect("the ship commits", system(command) == 0);
    GUI_MinimizeWindow(KC_DIFF_ID);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Editor));
    bool terminal = !GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal))->minimized;
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Terminal));      // Over the Project window
    KC_GIT.next = 0;
    GUI_RestoreWindow(KC_WIN_ID(EKC_Win_Explorer)); GUI_RaiseWindow(KC_WIN_ID(EKC_Win_Explorer)); Frames(2);
    Rectangle tab = APP.shape_project_tabs;
    tab.x += GUI_TabWidth(&(GUI_Tab){ .label = "Home" }, tab.height, GUI_GetFont()) + GUI_TabWidth(&(GUI_Tab){ .label = "Files" }, tab.height, GUI_GetFont());
    tab.width = 20;
    Click(tab);
    TEST_Expect("a click on Git shows its tab", APP.project_tab == EKC_ProjectTab_Git);
    TEST_Expect("git is read", WaitFor(GitRead, 10));
    TEST_ExpectString("it says the branch", KC_GIT.log.branch, session->branch);
    TEST_Expect("the ship's commit first, apart from the project's", KC_GIT.log.own == 1 && KC_GIT.log.count == 2 && KC_GIT.log.changes == 2);

    Click((Rectangle){ KC_GIT.area.x, KC_GIT.area.y + KC_GitRowY(0), 100, APP.mono.ch });
    TEST_Expect("a click on a commit opens the Diff window", GUI_GetWindow(KC_DIFF_ID) != NULL && !GUI_GetWindow(KC_DIFF_ID)->minimized
        && strcmp(KC_DIFF.hash, KC_GIT.log.commits[0].hash) == 0);
    TEST_Expect("with its files", WaitFor(DiffTwoFiles, 10) && KC_DIFF.file == 0 && KC_DIFF.diff.added == 2);
    TEST_ExpectString("and its message", KC_DIFF.diff.subject, "feat: of the ship");
    Frames(2);
    float row = (APP.mono.ch + 4) * 2;
    Click((Rectangle){ KC_DIFF.area_files.x, KC_DIFF.area_files.y + row, 100, row });
    TEST_Expect("a click on a file shows its lines", KC_DIFF.file == 1 && strcmp(KC_DIFF.diff.files[1].path, "new.txt") == 0 && KC_DIFF.rows == 2);
    TEST_Expect("the Diff window leaves the commits in sight", KC_DIFF.area_lines.x + KC_DIFF.area_lines.width <= KC_GIT.area.x);

    Click((Rectangle){ KC_GIT.area.x, KC_GIT.area.y + KC_GitRowY(-1), 100, APP.mono.ch });
    TEST_Expect("what is not committed too", KC_DIFF.hash[0] == '\0' && WaitFor(DiffTwoFiles, 10) && KC_DIFF.diff.files[1].binary && KC_DIFF.diff.added == 1);
    snprintf(command, sizeof(command), "echo other > '%s/other.txt'", session->dir);
    TEST_Expect("it follows the disk", system(command) == 0 && WaitFor(DiffThreeFiles, 10) && strcmp(KC_DIFF.diff.files[KC_DIFF.file].path, "main.c") == 0);
    APP.project_tab = EKC_ProjectTab_Files;
    GUI_MinimizeWindow(KC_DIFF_ID); Frame();
    snprintf(command, sizeof(command), "cd '%s' && git reset -q --hard HEAD~1 && rm -f other.txt", session->dir);
    TEST_Expect("the ship as it was", system(command) == 0);
    if (terminal) GUI_RestoreWindow(KC_WIN_ID(EKC_Win_Terminal));
}

static void RestartEnds(void)
{
    for (double until = RealTime() + 10; APP.rebuild.running && RealTime() < until;) Frame();
    Frame();
}

static void Click(Rectangle button)
{
    TEST_IN.mouse = Center(button); Frame();
    TEST_Click(Center(button)); Frame();
    TEST_Release(); Frame();
}

// The next executable, with nothing in memory: the ships of sessions.ini
static int NextTakesOver(void)
{
    for (int i = 0; i < KC_MAX_TERMS; i++) {
        memset(&APP.terms[i], 0, sizeof(APP.terms[i]));
        APP.terms[i].fd = APP.terms[i].pid = -1;
        APP.term_used[i] = false;
    }
    for (int i = 0; i < APP.session_count; i++) {
        APP.sessions[i].term = -1;
        APP.sessions[i].state = EKC_Ship_Dormant;
        APP.sessions[i].activity[0] = '\0';
        APP.sessions[i].claude_ready = false;
    }
    return KC_AppTakeOver();
}

// The first line of the handover's file changed
static void HandoverSays(const char *format, int pid)
{
    char path[KC_PATH_MAX], command[2 * KC_PATH_MAX], line[64];
    KC_AppHandoverPath(path, sizeof(path));
    snprintf(line, sizeof(line), format, pid);
    snprintf(command, sizeof(command), "sed -i '1s/.*/%s/' '%s'", line, path);
    TEST_Expect("the handover's file", system(command) == 0);
}

// A restart leaves Claude Code and the terminals running, in the middle of a
// turn; what cannot go on is told before, and goes on by itself after
static void TestHandover(void)
{
    KC_Session *session = &APP.sessions[0];
    KC_SessionOutboxClear(session);
    KC_TermPaste(&APP.terms[session->term], "before the restart\n");
    TEST_Expect("a turn", ClaudeShows("before the restart", 3));
    session->state = EKC_Ship_Working;
    snprintf(session->activity, sizeof(session->activity), "Thinking hard");
    pid_t pid = APP.terms[session->term].pid;
    int terminals = 0, command = KC_AppCommandSlot(EKC_Cmd_Build), taken;
    for (int i = 0; i < KC_MAX_TERMS; i++) terminals += APP.term_used[i] && APP.terms[i].running;
    TEST_Expect("handover: it is written", KC_AppHandOver());
    taken = NextTakesOver(); Frame();
    TEST_Expect("handover: every process is taken", taken == terminals && taken > 0);
    TEST_Expect("handover: the ship goes on in its turn", session->term >= 0 && APP.terms[session->term].running && APP.terms[session->term].pid == pid
        && session->state == EKC_Ship_Working && strcmp(session->activity, "Thinking hard") == 0 && session->outbox_state == EKC_Outbox_Empty);
    TEST_Expect("handover: with its screen", ClaudeShows("before the restart", 0));
    TEST_Expect("handover: a build that ended too", command >= 0 && KC_AppCommandSlot(EKC_Cmd_Build) == command && !APP.terms[command].running);
    KC_TermPaste(&APP.terms[session->term], "after it\n");
    TEST_Expect("handover: and its keyboard", ClaudeShows("after it", 3));

    // The file stays until the IDE is up: one that fell before that leaves it,
    // and the one after resumes the turn that was cut
    char path[KC_PATH_MAX];
    KC_AppHandoverPath(path, sizeof(path));
    TEST_Expect("handover: its file waits for the IDE to be up", access(path, F_OK) == 0);
    KC_AppHandoverDone();
    TEST_Expect("handover: then it goes", access(path, F_OK) != 0);
    TEST_Expect("handover: again", KC_AppHandOver());
    HandoverSays("KC-HANDOVER 1 %d", 1 << 30);
    KC_Terminal fallen = APP.terms[session->term];
    TEST_Expect("handover: of an IDE that fell, nothing is taken", NextTakesOver() == 0);
    TEST_Expect("handover: the turn it cut goes on by itself", session->term >= 0 && APP.terms[session->term].running
        && APP.terms[session->term].pid != pid && strcmp(session->outbox, KC_SESSION_GO_ON) == 0);
    kill(-fallen.pid, SIGKILL);
    waitpid(fallen.pid, NULL, 0);
    close(fallen.fd);
    KC_AppHandoverDone();

    // Another version of the file: the processes end, the turn goes on
    KC_SessionOutboxClear(session);
    session->state = EKC_Ship_Working;
    pid = APP.terms[session->term].pid;
    TEST_Expect("handover: once more", KC_AppHandOver());
    HandoverSays("KC-HANDOVER 99 %d", (int)getpid());
    TEST_Expect("handover: another format is not taken", NextTakesOver() == 0);
    int status;
    double until = RealTime() + 5;
    while (waitpid(pid, &status, WNOHANG) == 0 && RealTime() < until) Frame();
    TEST_Expect("handover: nobody is left running behind", kill(pid, 0) != 0);
    TEST_Expect("handover: the turn goes on in another", APP.terms[session->term].running && strcmp(session->outbox, KC_SESSION_GO_ON) == 0);
    KC_AppHandoverDone();

    // To a version that cannot take them: the user decides
    KC_SessionOutboxClear(session);
    session->state = EKC_Ship_Working;
    char old[KC_PATH_MAX], own[KC_PATH_MAX];
    snprintf(own, sizeof(own), "%s", APP.executable);
    snprintf(old, sizeof(old), "%s/fake-claude", base);
    snprintf(APP.executable, sizeof(APP.executable), "%s", old);
    KC_AppRestart(); Frames(2);
    TEST_Expect("handover: a version without it asks before it cuts a turn", !APP.quit && APP.restart_step == EKC_Restart_Cuts
        && strcmp(APP.restart_detail, "Probe\n") == 0 && KC_RESTART_GO.width > 0 && !GUI_GetWindow(KC_RESTART_ID)->minimized);
    Click(KC_RESTART_GO);
    TEST_Expect("handover: yes: it restarts", APP.quit && APP.restart && !KC_AppHandOver());
    KC_AppInterrupted();
    TEST_Expect("handover: and the ship will be told to go on", strcmp(session->outbox, KC_SESSION_GO_ON) == 0);
    APP.quit = APP.restart = false;
    KC_SessionOutboxClear(session);
    session->state = EKC_Ship_Waiting;
    KC_AppRestart();
    TEST_Expect("handover: with nobody at work it does not ask", APP.quit && APP.restart);
    APP.quit = APP.restart = false;
    snprintf(APP.executable, sizeof(APP.executable), "%s", own);
    GUI_MinimizeWindow(KC_RESTART_ID); Frame();
}

// A ship's version of the IDE: RESTART syncs its worktree with the project's
// branch, builds it and starts it; conflicts go to a new ship with one click
static void TestShipRestart(const char *repo)
{
    KC_Session *session = &APP.sessions[0];
    char command[4096], built[KC_PATH_MAX + 64];
    TEST_Expect("a ship of another project has no Restart", !KC_AppShipRestarts(0) && KC_SpaceButtonRect(0, EKC_Button_Restart).width == 0);
    snprintf(command, sizeof(command), "cd '%s' && mkdir -p run src && : > src/_ui_desk.h && printf '/bin/\\n*.png\\n' > .gitignore && "
        "echo 'mkdir -p bin/dbg-linux && cp main.c bin/dbg-linux/kairos-commander && chmod +x bin/dbg-linux/kairos-commander' > run/build-linux.sh && "
        "git add -A && git commit -qm build && cd '%s' && git merge -q $(git -C '%s' symbolic-ref --short HEAD) && "
        "echo ship > ship.txt && git add ship.txt && git commit -qm ship && cd '%s' && echo more > more.txt && git add -A && git commit -qm more",
        repo, session->dir, repo, repo);
    TEST_Expect("a project that builds the IDE, ahead of its ship", system(command) == 0);
    KC_SpaceOpenCockpit(0); Frames(2);
    TEST_Expect("the IDE's own project: Build and restart instead of Run, no Stop", KC_AppIsItself(repo) && KC_AppShipRun(0) == EKC_ShipRun_Integrated
        && KC_SpaceButtonRect(0, EKC_Button_Restart).width > 0 && KC_SpaceButtonRect(0, EKC_Button_Run).width == 0
        && KC_SpaceButtonRect(0, EKC_Button_Stop).width == 0);
    Click(KC_SpaceButtonRect(0, EKC_Button_Restart));
    TEST_ExpectString("which restarts the IDE with the main checkout", APP.restart_root, repo);
    RestartEnds();
    TEST_Expect("not a second IDE", APP.quit && APP.restart && strncmp(APP.executable, repo, strlen(repo)) == 0);
    APP.quit = APP.restart = false;
    KC_AppSetIntegrate(0, false); Frames(2);
    TEST_Expect("not integrating: Build and restart too", KC_AppShipRun(0) == EKC_ShipRun_Restart && KC_SpaceButtonRect(0, EKC_Button_Run).width == 0
        && KC_SpaceButtonRect(0, EKC_Button_Restart).width > 0);
    Click(KC_SpaceButtonRect(0, EKC_Button_Restart));
    GUI_Window *window = GUI_GetWindow(KC_RESTART_ID);
    TEST_Expect("RESTART asks first", window != NULL && !window->minimized && !APP.rebuild.running && !APP.quit && KC_RESTART_GO.width > 0);
    Click(KC_RESTART_GO);
    RestartEnds();
    snprintf(built, sizeof(built), "%s/bin/dbg-linux/kairos-commander", session->dir);
    TEST_Expect("it quits to start the ship's version", APP.quit && APP.restart && strcmp(APP.executable, built) == 0);
    snprintf(command, sizeof(command), "cd '%s' && test -f more.txt -a -f ship.txt && test ! -e '%s/ship.txt'", session->dir, repo);
    TEST_Expect("synced: the project's work in the ship, not the other way", system(command) == 0);
    APP.quit = APP.restart = false;
    KC_AppVersion();
    TEST_ExpectString("it knows the version it is", APP.version, session->branch);
    KC_AppRestart();
    TEST_ExpectString("File > Build and restart goes back to the project's", APP.restart_root, repo);
    RestartEnds();
    TEST_Expect("and starts it", APP.quit && strncmp(APP.executable, repo, strlen(repo)) == 0);
    APP.quit = APP.restart = false;
    KC_AppVersion();
    TEST_Expect("which is nobody's version", APP.version[0] == '\0');

    snprintf(command, sizeof(command), "cd '%s' && echo one > main.c && git commit -qam one && cd '%s' && echo two > main.c && git commit -qam two", repo, session->dir);
    TEST_Expect("the ship and the project change the same line", system(command) == 0);
    KC_AppRestartAsk(0); Frames(2);
    Click(KC_RESTART_GO);
    RestartEnds();
    TEST_Expect("conflicts: no restart, they are told", !APP.quit && APP.restart_step == EKC_Restart_Conflicts     // Not APP.status: the reload of main.c may come after
        && strcmp(APP.restart_detail, "main.c\n") == 0 && KC_RESTART_SEND.width > 0);
    snprintf(command, sizeof(command), "cd '%s' && test -z \"$(git status --porcelain -uno)\" && test \"$(cat main.c)\" = two", session->dir);
    TEST_Expect("the ship's worktree as it was", system(command) == 0);
    Click(KC_RESTART_SEND);
    TEST_Expect("one click: a new ship with them", APP.session_count == 2 && strstr(APP.sessions[1].prompt, "main.c") != NULL
        && strstr(APP.sessions[1].prompt, session->branch) != NULL && strcmp(APP.sessions[1].repo, repo) == 0);
    TEST_Expect("its cockpit opens, the window goes", KC_SpaceCockpitShown(1) && GUI_GetWindow(KC_RESTART_ID)->minimized);
    for (double until = RealTime() + 10; APP.sessions[1].term < 0 && RealTime() < until;) Frame();
    TEST_Expect("and its Claude Code starts", APP.sessions[1].term >= 0);
}

// A ship: a session in its own worktree, its state from hook events, its
// cockpit's monitor and buttons, and back to orbit with it still running
static void TestShips(void)
{
    char command[2048], repo[600];
    snprintf(repo, sizeof(repo), "%s/repo", base);
    snprintf(command, sizeof(command),
        "mkdir -p '%s' && cd '%s' && git init -q && git config user.email t@t && git config user.name t && "
        "printf 'int main;\n' > main.c && printf '[commands]\nbuild = echo built-in-$(basename $PWD)\nrun = sleep 30\n' > .kairos-commander.ini && "
        "git add -A && git commit -qm init", repo, repo);
    TEST_Expect("a repository to fly from", system(command) == 0);
    for (int i = 0; i < EKC_Win_Count; i++) GUI_MinimizeWindow(KC_WIN_ID(i));     // Space in sight
    TEST_Expect("a ship is launched", KC_AppNewSession(repo, "Probe", "") && APP.session_count == 1);
    KC_Session *session = &APP.sessions[0];
    TEST_Expect("in a worktree of its own", session->worktree && strstr(session->dir, "/worktrees/probe-") != NULL);
    TEST_Expect("Claude Code starts once the worktree exists", WaitFor(ShipReady, 10) && APP.terms[session->term].running);

    // An instruction before Claude Code is up waits for it, whole, then
    // goes; it is kept until Claude Code says it arrived
    APP.session = 0;
    TEST_Expect("an instruction is taken before Claude Code starts", KC_AppSendToClaude("early words"));
    Frames(30);
    TEST_Expect("it waits for Claude Code's SessionStart", session->outbox_state == EKC_Outbox_Queued && !ClaudeShows("early words", 0));
    TEST_Expect("one at a time: the next one is refused, not lost", !KC_AppSendToClaude("second words"));
    HookEvent(session, "{\"hook_event_name\":\"SessionStart\",\"source\":\"startup\"}");
    TEST_Expect("Claude Code up: it is typed", ClaudeShows("early words", 3));
    TEST_Expect("then its Enter", WaitFor(OutboxSent, 3));
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"early words\"}");
    TEST_Expect("UserPromptSubmit: it arrived", WaitFor(OutboxEmpty, 3));
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"Port it\"}");
    HookEvent(session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"TodoWrite\",\"tool_input\":{\"todos\":["
        "{\"content\":\"One\",\"status\":\"completed\",\"activeForm\":\"Doing one\"},"
        "{\"content\":\"Two\",\"status\":\"in_progress\",\"activeForm\":\"Doing two\"}]}}");
    TEST_Expect("its hook events give its state and tasks", WaitFor(ShipWorking, 3));
    // What is left of its context window and of the plan, from Claude Code's
    // status line
    StatusLine(session, "{\"rate_limits\":{\"five_hour\":{\"used_percentage\":76,\"resets_at\":4102444800},\"seven_day\":{\"used_percentage\":12,\"resets_at\":1000}},"
        "\"context_window\":{\"context_window_size\":1000000,\"used_percentage\":50}}");
    TEST_Expect("the plan's limits are known", WaitFor(PlanKnown, 3) && session->ctx_percent == 50);
    TEST_Expect("what is left; a window that ended has all of it", KC_LimitLeft(&KC_PlanSource()->limit_hours) == 24
        && KC_LimitLeft(&KC_PlanSource()->limit_week) == 100);
    // Its tasks.md, live, instead of Claude Code's own list
    WriteTasks(session, "[x] One\n[>] Two\n    [x] a\n    [ ] b\n[!] Three: no\n[ ] Four\n");
    TEST_Expect("its tasks.md gives its progress", WaitFor(TasksReported, 3) && KC_SessionPercent(session) == 37);
    Frames(2);
    Rectangle panel = KC_LaneRect(0);
    TEST_Expect("its panel: the ship at the left, as tall as the panel at most", SPACE.lane_of[0] == 0
        && SPACE.ships_view[0].position.x < panel.x + panel.width / 4 && panel.height >= KC_LANE_LINES(2) - 2);

    // A click on the ship: its cockpit, its worktree the open project
    Rectangle ship = KC_SpaceShipRect(0);
    TEST_IN.mouse = Center(ship); Frame();
    TEST_Click(Center(ship)); Frame();
    TEST_Release(); Frame();
    TEST_Expect("a click on the ship opens its cockpit window", KC_SpaceCockpitShown(0) && GUI_GetWindowZ(KC_SHIP_WIN_ID(0)) == 0 && APP.session == 0);
    TEST_Expect("docked in the first cockpit column", GUI_GetDockedWindow(KC_SLOT_AGENT_A) == KC_SHIP_WIN_ID(0));
    TEST_Expect("its worktree is the open project", WaitFor(WorktreeOpen, 3));

    // The project window says whose files it shows, and opens them even
    // when the editor was never opened on this desk
    GUI_Window *project = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
    GUI_RestoreWindow(project->id); Frame(); Frame();
    TEST_ExpectString("the project window names the ship", project->title, "Project: Probe");
    if (GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor)) != NULL) GUI_RemoveWindow(KC_WIN_ID(EKC_Win_Editor));
    Frame();
    TEST_Expect("a click on a file of the worktree", ClickRow("main.c"));
    TEST_Release(); Frame();
    GUI_Window *shown = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
    TEST_Expect("opens it in the editor, shown", shown != NULL && !shown->minimized && APP.doc_selected >= 0
        && strstr(APP.docs[APP.doc_selected].path, "/worktrees/probe-") != NULL);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Editor));

    // The menu bar: File > Recent... > Open another... opens the chooser for
    // the Project window; a project opened so stays there, the cockpit open,
    // until a cockpit comes to the front again
    FileItem(2); Frames(2);
    Click(KC_RecentAnother); Frames(2);
    GUI_Window *chooser = GUI_GetWindow(KC_LAUNCHER_ID);
    TEST_Expect("File > Recent... > Open another... opens the chooser", chooser != NULL && !chooser->minimized);
    TEST_ExpectString("for the project window", chooser->title, "Change project");
    GUI_MinimizeWindow(KC_LAUNCHER_ID);
    KC_DeskShowProject(repo); Frames(10);
    TEST_Expect("the chosen project shows, no ship selected", APP.project_open && strcmp(APP.project, repo) == 0 && APP.session == -1);
    KC_SpaceOpenCockpit(0); Frame();
    TEST_Expect("the cockpit in front: its worktree again", WaitFor(WorktreeOpen, 3) && APP.session == 0);
    GUI_MinimizeWindow(project->id); Frame();
    TEST_Expect("no shell is added to its Claude Code", APP.term_count == 1);

    // The clock at the right of the bar: its AM/PM changes to 24 hours and back
    Vector2 half = { GetScreenWidth() - KC_CLOCK_HALF_W / 2.0f, KC_MENU_H / 2.0f };
    for (int i = 0; i < 2; i++) {
        TEST_IN.mouse = half; Frame();
        TEST_Click(half); Frame();
        TEST_Release(); Frame();
        KC_Settings clock;
        KC_SettingsLoad(&clock);
        TEST_Expect(i == 0 ? "the clock's AM/PM: 24 hours, kept" : "its 24H: AM/PM again",
            APP.settings.clock_24h == (i == 0) && clock.clock_24h == (i == 0));
    }

    // Options > Text size: - and + leave the menu open, the size is kept
    Vector2 options = { KC_MENU_BUTTON_W + 48, KC_MENU_H / 2.0f };
    Vector2 more    = { KC_MENU_BUTTON_W + KC_MENU_W - KC_MENU_STEP_W / 2.0f, KC_MENU_H + KC_ROW_H * 5.5f };
    Vector2 less    = { more.x - KC_MENU_STEP_W, more.y };
    TEST_IN.mouse = options; Frame();
    TEST_Click(options); Frame();
    TEST_Release(); Frame();
    for (int i = 0; i < 2; i++) {
        TEST_IN.mouse = more; Frame();
        TEST_Click(more); Frame();
        TEST_Release(); Frame();
    }
    KC_Settings kept;
    KC_SettingsLoad(&kept);
    TEST_Expect("Options > Text size + twice, the menu open", APP.mono.scale == 2 && kept.font_scale == 2);
    for (int i = 0; i < 3; i++) {
        TEST_IN.mouse = less; Frame();
        TEST_Click(less); Frame();
        TEST_Release(); Frame();
    }
    TEST_Expect("- goes back, 1x the smallest", APP.mono.scale == 1);
    // Options > Music: off is kept in settings.ini, on again too
    Vector2 music = { options.x, KC_MENU_H + KC_ROW_H * 2.5f };
    for (int i = 0; i < 2; i++) {
        TEST_IN.mouse = music; Frame();
        TEST_Click(music); Frame();
        TEST_Release(); Frame();
        KC_SettingsLoad(&kept);
        TEST_Expect(i == 0 ? "Options > Music: off, kept" : "Music: on again, kept",
            APP.settings.music_on == (i == 1) && kept.music_on == (i == 1));
        TEST_IN.mouse = options; Frame();
        TEST_Click(options); Frame();
        TEST_Release(); Frame();
    }
    TEST_Click(options); Frame();
    TEST_Release(); Frame();

    // Claude Code's own screen in the cockpit: a click gives it the keyboard,
    // what is typed goes straight to it, once, Escape too
    KC_Cockpit *cockpit = &SPACE.cockpits[0];
    KC_Terminal *claude = &APP.terms[session->term];
    cockpit->show_art = false; Frames(2);      // Compact: alone it takes both columns, room for the art
    TEST_Expect("with room, the cockpit shows Claude Code's screen", cockpit->embedded && cockpit->screen_rect.width >= KC_SCREEN_MIN_COLS * APP.mono.cw);
    TEST_Expect("at the monitor's size", claude->cols == (int)((cockpit->screen_rect.width - KC_SCROLLBAR_W - 8) / APP.mono.cw));
    Vector2 on_screen = { cockpit->screen_rect.x + 40, Center(cockpit->screen_rect).y };   // Left of the floating Terminal window
    TEST_IN.mouse = on_screen; Frame();
    TEST_Click(on_screen); Frame();
    TEST_Release(); Frame();
    TEST_Expect("a click on it gives it the keyboard", GUI_IsFocused(KC_TERMINAL_FOCUS(session->term)));
    TEST_Type("straight"); Frame();
    TEST_Key(KEY_ENTER); Frame();
    TEST_Expect("typing goes to Claude Code", ClaudeShows("straight", 3));
    TEST_Key(KEY_ESCAPE); Frame();
    TEST_Expect("Escape is Claude Code's, the cockpit stays", KC_SpaceCockpitShown(0) && ClaudeShows("^[", 3));
    TEST_Key(KEY_ENTER); Frame();
    // One place at a time: the Terminal window says where it is, and takes it
    int cols = claude->cols;
    KC_AppShowWindow(EKC_Win_Terminal); Frames(3);
    TEST_Expect("the Terminal window leaves it in the cockpit", KC_AppSelectedTerminal() == claude && KC_SpaceCockpitOfTerm(session->term) == 0 && claude->cols == cols);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Terminal)); Frame();
    KC_SpaceButton(0, EKC_Button_Terminal); Frames(2);
    TEST_Expect("TERMINAL opens a shell of the worktree", APP.term_count == 2 && KC_AppSelectedTerminal() != claude
        && strcmp(KC_AppSelectedTerminal()->cwd, session->dir) == 0 && cockpit->embedded);
    KC_AppCloseTerminal(APP.term_selected);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Terminal)); Frame();
    KC_SpaceOpenCockpit(0); Frame();
    Rectangle change_screen = cockpit->screen_button;
    TEST_IN.mouse = Center(change_screen); Frame();
    TEST_Click(Center(change_screen)); Frame();
    TEST_Release(); Frame();
    TEST_Expect("its button changes to the conversation", !cockpit->embedded && cockpit->screen == 1 && KC_SpaceCockpitOfTerm(session->term) == -1);

    // The instruction field, an ImKairos input in the main monitor: Enter
    // sends it to Claude Code
    GUI_SetFocus(SPACE.cockpits[0].input); Frame();
    TEST_Type("hello ship"); Frame();
    TEST_ExpectString("typing goes to the instruction field", SPACE.cockpits[0].input, "hello ship");
    TEST_Key(KEY_ENTER); Frame();
    TEST_Expect("Enter sends it to Claude Code", ClaudeShows("hello ship", 3) && SPACE.cockpits[0].input[0] == '\0');
    TEST_Expect("its Enter apart", WaitFor(OutboxSent, 3));
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"hello ship\"}");
    TEST_Expect("and it arrived", WaitFor(OutboxEmpty, 3));

    // An image Claude names in its answer: listed in the cockpit, opened in
    // the image window, read again when the file changes
    char shot[KC_PATH_MAX + 32];
    snprintf(shot, sizeof(shot), "%s/look.png", session->dir);
    Image look = GenImageColor(40, 30, RED);
    TEST_Expect("a screenshot in the worktree", ExportImage(look, shot));
    UnloadImage(look);
    HookEvent(session, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"It looks like [this](look.png).\"}");
    TEST_Expect("the answer arrives", WaitFor(ShipAnswered, 3));
    char images[4][KC_PATH_MAX];
    TEST_Expect("the cockpit lists its image", KC_SessionImages(session, images, 4) == 1 && strcmp(images[0], shot) == 0);
    KC_SpaceOpenImage(0, 0); Frame(); Frame();
    GUI_Window *image = GUI_GetWindow(KC_IMAGE_ID);
    TEST_Expect("it opens in the image window", image != NULL && !image->minimized && IsTextureValid(SPACE.image) && SPACE.image.width == 40);
    KC_SpaceSetScreen(0, 2); Frames(2);
    TEST_Expect("over the images with Claude Code's screen", cockpit->embedded
        && cockpit->screen_rect.y + cockpit->screen_rect.height + APP.mono.ch + 8 < GUI_GetWindow(KC_SHIP_WIN_ID(0))->shape.y + GUI_GetWindow(KC_SHIP_WIN_ID(0))->shape.height);
    Vector2 listed = { cockpit->screen_rect.x + cockpit->screen_rect.width * 0.75f, cockpit->screen_rect.y + cockpit->screen_rect.height + 14 };
    GUI_MinimizeWindow(KC_IMAGE_ID); Frame();
    TEST_IN.mouse = listed; Frame();
    TEST_Click(listed); Frame();
    TEST_Release(); Frame();
    TEST_Expect("where a click opens it too", !GUI_GetWindow(KC_IMAGE_ID)->minimized);
    KC_SpaceSetScreen(0, 1); Frame();
    TEST_ExpectString("named in its title", image->title, "Image: look.png");
    GUI_MinimizeWindow(KC_IMAGE_ID); Frame();
    // With images listed the field stays where it is: a click on it, two
    // lines (Shift+Enter), Enter sends them
    KC_SpaceOpenCockpit(0); Frame(); Frame();
    Rectangle field = SPACE.cockpits[0].input_rect;
    TEST_IN.mouse = Center(field); Frame();
    TEST_Click(Center(field)); Frame();
    TEST_Release(); Frame();
    TEST_Expect("a click on the field gives it the keyboard", GUI_IsFocused(SPACE.cockpits[0].input));
    TEST_Type("line one"); Frame();
    Press(KEY_LEFT_SHIFT, KEY_ENTER);
    TEST_Type("line two"); Frame();
    TEST_ExpectString("Shift+Enter is a new line", SPACE.cockpits[0].input, "line one\nline two");
    TEST_Key(KEY_ENTER); Frame();
    TEST_Expect("Enter sends both lines", SPACE.cockpits[0].input[0] == '\0' && strcmp(session->outbox, "line one\nline two") == 0);
    TEST_Expect("and they reach Claude Code", ClaudeShows("line two", 3) && WaitFor(OutboxSent, 3));
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"line one\\nline two\"}");
    TEST_Expect("taken", WaitFor(OutboxEmpty, 3));

    // In the Project window an image opens in the image window, not as text
    GUI_Window *files = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
    GUI_RestoreWindow(files->id); GUI_RaiseWindow(files->id);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Terminal));        // Floating windows cover docked ones
    KC_ExplorerScan(&APP.explorer); Frame(); Frame();
    int docs = APP.doc_count;
    TEST_IN.mouse = (Vector2){ APP.shape_tree.x + 40, APP.shape_tree.y + 4 }; Frame();
    TEST_Expect("a click on look.png in the project", ClickRow("look.png"));
    TEST_Release(); Frame();
    TEST_Expect("opens it in the image window", !GUI_GetWindow(KC_IMAGE_ID)->minimized && APP.doc_count == docs);
    GUI_MinimizeWindow(KC_IMAGE_ID); GUI_MinimizeWindow(files->id); Frame();

    // An authorization: ALLOW answers Claude Code's prompt
    HookEvent(session, "{\"hook_event_name\":\"PermissionRequest\",\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"make test\"}}");
    TEST_Expect("a permission request shows", WaitFor(ShipAsks, 3) && strcmp(session->permission, "Bash make test") == 0);
    KC_AppAnswerPermission(true);
    TEST_Expect("answered, it works again", session->state == EKC_Ship_Working && session->permission[0] == '\0');

    // The cockpit shows [Integrate] [Run] [Stop] and below [Terminal]
    // [Diff] [Rename] [Hangar]; Build (F7) runs the worktree's build; CODE
    // and DIFF open their windows
    static const EKC_Button order[] = { EKC_Button_Integrate, EKC_Button_Run, EKC_Button_Stop,
                                        EKC_Button_Terminal, EKC_Button_Diff, EKC_Button_Rename, EKC_Button_Hangar };
    bool in_order = true;
    for (int k = 1; k < 7; k++) {
        Rectangle a = KC_SpaceButtonRect(0, order[k - 1]), b = KC_SpaceButtonRect(0, order[k]);
        in_order &= a.width > 0 && b.width > 0 && (k == 3 ? b.y > a.y : b.y == a.y && b.x > a.x);
    }
    TEST_Expect("the buttons: Integrate, Run, Stop; Terminal, Diff, Rename, Hangar below", in_order);
    TEST_Expect("no Build, Test or Code button in the cockpit", SPACE.cockpits[0].buttons[EKC_Button_Code].width == 0 && SPACE.cockpits[0].buttons[EKC_Button_Build].width == 0
        && SPACE.cockpits[0].buttons[EKC_Button_Test].width == 0 && SPACE.cockpits[0].buttons[EKC_Button_Run].width > 0);
    KC_SpaceButton(0, EKC_Button_Build); Frame();
    char built[128];
    snprintf(built, sizeof(built), "built-in-%s", KC_Basename(session->dir));
    TEST_Expect("BUILD runs the build in the worktree", WaitTerminal(built, 5));

    // STOP stops the ship's commands, never its Claude Code: with its
    // terminal selected and nothing else running, Claude Code goes on
    TEST_Expect("the build ends", WaitFor(ShipBuildDone, 5));
    for (int i = 0; i < APP.term_count; i++) if (APP.term_order[i] == session->term) APP.term_selected = i;
    KC_SpaceButton(0, EKC_Button_Stop); Frames(5);
    TEST_Expect("STOP with nothing running leaves Claude Code alone", APP.terms[session->term].running && APP.terms[session->term].stop_time == 0);
    Rectangle run = KC_SpaceButtonRect(0, EKC_Button_Run);
    TEST_IN.mouse = Center(run); Frame();
    TEST_Click(Center(run)); Frame();
    TEST_Release(); Frame();
    TEST_Expect("RUN starts the run", KC_ShipCommandTerm(session, EKC_Cmd_Run) != NULL && KC_ShipCommandTerm(session, EKC_Cmd_Run)->running);
    TEST_Expect("Integrate on: the integrated version, built first, in the ship's terminal", KC_AppShipRun(0) == EKC_ShipRun_Integrated
        && WaitTerminal("built-in-repo", 5));
    KC_SpaceButton(0, EKC_Button_Stop);
    TEST_Expect("STOP stops the run", WaitFor(ShipRunStopped, 5));
    TEST_Expect("and Claude Code goes on", APP.terms[session->term].running && APP.terms[session->term].stop_time == 0);
    session->integrate = false;
    KC_SpaceButton(0, EKC_Button_Run);
    KC_Terminal *version = KC_ShipCommandTerm(session, EKC_Cmd_Run);
    char where[KC_PATH_MAX] = "", link[64];
    snprintf(link, sizeof(link), "/proc/%d/cwd", (int)version->pid);
    for (double until = RealTime() + 5; strcmp(where, session->dir) != 0 && RealTime() < until; Frame()) {
        ssize_t length = readlink(link, where, sizeof(where) - 1);
        where[length > 0 ? length : 0] = '\0';
    }
    TEST_Expect("Integrate off: the ship's own version", KC_AppShipRun(0) == EKC_ShipRun_Version);
    TEST_ExpectString("in its worktree", where, session->dir);
    KC_SpaceButton(0, EKC_Button_Stop);
    TEST_Expect("it stops too", WaitFor(ShipRunStopped, 5));
    session->integrate = true;
    char branch[96];
    KC_AppMainBranch(branch, sizeof(branch));
    KC_AppRunIntegrated();
    TEST_Expect("Project > Run dev: the main checkout's branch", branch[0] != '\0' && strcmp(branch, session->branch) != 0
        && KC_ShipCommandTerm(session, EKC_Cmd_Run)->running && WaitTerminal("built-in-repo", 5));
    KC_SpaceButton(0, EKC_Button_Stop);
    TEST_Expect("and stops", WaitFor(ShipRunStopped, 5));
    KC_SpaceButton(0, EKC_Button_Code); Frame();
    GUI_Window *editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
    TEST_Expect("CODE shows the editor", editor != NULL && !editor->minimized);
    GUI_RestoreWindow(KC_WIN_ID(EKC_Win_Explorer)); Frame();
    KC_SpaceButton(0, EKC_Button_Diff); Frame();
    TEST_Expect("DIFF opens the diff window", GUI_GetWindow(KC_DIFF_ID) != NULL && !GUI_GetWindow(KC_DIFF_ID)->minimized
        && strcmp(KC_DIFF.hash, KC_GIT_SHIP) == 0);
    TestGitTab(session);

    // The hangar: a ship sent there leaves the orbit and its cockpit is put
    // away; launched, it is back in its lane. The desk's right windows have
    // no title bar and cannot be closed
    TEST_Expect("the orbit and the project are fixed", GUI_GetWindow(KC_ORBIT_ID)->no_title && GUI_GetWindow(KC_ORBIT_ID)->no_close
        && GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer))->no_title && GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer))->no_close);
    // The floating windows are over the docked cockpit: out of the mouse's way
    GUI_MinimizeWindow(KC_DIFF_ID);
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Editor));
    KC_SpaceOpenCockpit(0); Frames(2);
    Click(KC_SpaceButtonRect(0, EKC_Button_Hangar)); Frame();
    TEST_Expect("to the hangar: out of the orbit, its cockpit away", SPACE.lane_of[0] < 0 && !KC_SpaceCockpitShown(0) && session->hangar);
    TEST_Expect("its Claude Code goes on in the hangar", APP.terms[session->term].running);
    SPACE.orbit_tab = 1; Frames(2);
    TEST_Expect("the hangar tab: no orbit canvas", SPACE.orbit_rect.width == 0);
    SPACE.orbit_tab = 0;
    SPACE.orbit_tab = 1; Frames(2);
    bool floating = !GUI_GetWindow(KC_WIN_ID(EKC_Win_Terminal))->minimized;
    GUI_MinimizeWindow(KC_WIN_ID(EKC_Win_Terminal)); Frame();     // Over it
    Click(SPACE.open_rect[0]); Frames(2);
    TEST_Expect("Open in its row opens its cockpit", KC_SpaceCockpitShown(0));
    if (floating) GUI_RestoreWindow(KC_WIN_ID(EKC_Win_Terminal));
    KC_SpaceOpenCockpit(0);
    SPACE.orbit_tab = 0; Frames(2);
    TEST_Expect("its cockpit opens from the hangar, the ship stays there", KC_SpaceCockpitShown(0) && session->hangar);
    Click(KC_SpaceButtonRect(0, EKC_Button_Hangar)); Frames(2);
    TEST_Expect("launched: back in its lane, its cockpit still open", SPACE.lane_of[0] == 0 && !session->hangar && KC_SpaceCockpitShown(0));
    // Written to in the hangar, it is launched by itself
    KC_SpaceSetHangar(0, true); KC_SpaceOpenCockpit(0); Frames(2);
    snprintf(SPACE.cockpits[0].input, sizeof(SPACE.cockpits[0].input), "back to work");
    GUI_SetFocus(SPACE.cockpits[0].input);
    TEST_Key(KEY_ENTER); Frames(2);
    TEST_Expect("written to in the hangar, it goes back to its lane", SPACE.lane_of[0] == 0 && !session->hangar
        && KC_SpaceCockpitShown(0) && strcmp(session->outbox, "back to work") == 0);
    TEST_Expect("and the instruction reaches Claude Code", ClaudeShows("back to work", 3) && WaitFor(OutboxSent, 3));
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"back to work\"}");
    TEST_Expect("taken", WaitFor(OutboxEmpty, 3));
    // Sent to the hangar while it works, it stays; spoken to there by any
    // way (here its terminal), its turn brings it back to the orbit
    KC_SpaceSetHangar(0, true); Frames(2);
    TEST_Expect("sent to the hangar while it works, it stays there", session->hangar && session->state == EKC_Ship_Working);
    HookEvent(session, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"Back.\"}");
    TEST_Expect("its turn ends in the hangar", WaitFor(ShipIdle, 3) && session->hangar);
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"typed in its terminal\"}");
    TEST_Expect("a new turn in the hangar: back in its lane", WaitFor(ShipOutOfHangar, 3) && SPACE.lane_of[0] == 0 && !session->parked);
    // Launched without a task, it has the project's name: its first
    // instruction names it. One named by the user keeps its name
    snprintf(session->name, sizeof(session->name), "repo");
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"again\"}");
    TEST_Expect("without a task, its first instruction names it", WaitFor(ShipRenamed, 3) && strcmp(session->name, "Port") == 0);    // "Port it", the oldest kept
    snprintf(session->name, sizeof(session->name), "Probe");
    HookEvent(session, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"once more\"}");
    Frames(30);
    TEST_Expect("a name of its own stays", strcmp(session->name, "Probe") == 0);
    KC_SpaceOpenCockpit(0); Frame();

    // Integrate: on at first; a click turns it off, and its hook has it
    char integrate[KC_PATH_MAX], own[96];
    snprintf(own, sizeof(own), "sessions/%s/integrate", session->id);
    KC_ConfigPath(own, integrate, sizeof(integrate));
    TEST_Expect("a ship integrates at first", session->integrate && FileExists(integrate));
    Click(KC_SpaceButtonRect(0, EKC_Button_Integrate)); Frame();
    char *told = LoadFileText(integrate);
    TEST_Expect("a click: Integrate off, told to its Claude Code", !session->integrate && told != NULL && strstr(told, "Integrate is OFF") != NULL);
    UnloadFileText(told);
    Click(KC_SpaceButtonRect(0, EKC_Button_Integrate)); Frame();
    TEST_Expect("and on again", session->integrate);

    // Its tasks, a row each; the subtasks of one, with a click on it
    Rectangle tasks = SPACE.cockpits[0].tasks_rect;
    float task_row  = APP.mono.ch + 2;
    TEST_Expect("the cockpit has a row per task, no subtasks", tasks.height >= 3 * task_row && tasks.height <= 4 * task_row && SPACE.cockpits[0].tasks_open == 0);
    int first = SPACE.cockpits[0].tasks_first;
    Click((Rectangle){ tasks.x, tasks.y + (1 - first) * task_row, 80, task_row }); Frame();     // Left of the floating Terminal window
    TEST_Expect("a click on the second one shows its subtasks", SPACE.cockpits[0].tasks_open == 2);
    // Compact, its tasks are its progress: no second monitor with them again
    TEST_Expect("the tasks once: no progress monitor in the compact cockpit", SPACE.cockpits[0].progress_rect.width == 0);
    WriteTasks(session, "[>] Another\n"); Frames(40);
    TEST_Expect("another list: nobody asked for them", session->task_count == 1 && SPACE.cockpits[0].tasks_open == 0);

    // Escape in the cockpit in front puts it away, the session still running
    KC_SpaceOpenCockpit(0); Frame();
    GUI_SetFocus(NULL);
    TEST_Key(KEY_ESCAPE); Frame();
    TEST_Expect("Escape puts the cockpit away", !KC_SpaceCockpitShown(0));
    TEST_Expect("its column is free again", GUI_GetDockedWindow(KC_SLOT_AGENT_A) == 0);
    TEST_Expect("its Claude Code goes on", APP.terms[session->term].running);
    KC_SpaceOpenCockpit(0); Frame();
    TEST_Expect("the cockpit again", KC_SpaceCockpitShown(0));
    GUI_MaximizeWindow(KC_SHIP_WIN_ID(0)); Frame();
    // The view of a cockpit: compact keeps only ImKairos controls, art the
    // art when there is any; no auto: compact unless it is asked for
    TEST_Expect("compact by default, even maximized", !APP.settings.cockpit_art && !SPACE.cockpits[0].art);
    KC_CockpitNextMode(0); Frame();
    TEST_Expect("View: the cockpit art (when it exists)", SPACE.cockpits[0].art == SPACE.loaded);
    KC_CockpitNextMode(0); Frame();
    TEST_Expect("View again: compact", !SPACE.cockpits[0].art);
    SPACE.cockpits[0].show_art = true; Frame();
    TEST_Expect("maximized: the full cockpit", GUI_GetWindow(KC_SHIP_WIN_ID(0))->maximized && SPACE.cockpits[0].buttons[EKC_Button_Hangar].width > KC_BUTTON_W);
    // A window the maximized cockpit covers comes to the front, it is not put away
    KC_DiffShow(KC_GIT_SHIP); Frame();
    GUI_RaiseWindow(KC_SHIP_WIN_ID(0)); Frame();
    Click(KC_SpaceButtonRect(0, EKC_Button_Diff)); Frame();
    TEST_Expect("DIFF over a maximized cockpit", !GUI_GetWindow(KC_DIFF_ID)->minimized && GUI_GetWindowZ(KC_DIFF_ID) == 0);
    GUI_MinimizeWindow(KC_DIFF_ID); GUI_RaiseWindow(KC_SHIP_WIN_ID(0)); Frame();
    // File > Restart: the ships awake and their cockpits, told to the next one
    char ships[200], expected[200];
    GUI_RestoreWindow(KC_SHIP_WIN_ID(0)); Frame();
    KC_DeskAwakeShips(ships, sizeof(ships));
    snprintf(expected, sizeof(expected), "%s:1,", session->id);
    TEST_Expect("restart: the running ship and its cockpit are kept", strcmp(ships, expected) == 0);
    KC_SpaceCloseCockpit(0);
    KC_AppFreeTerminal(session->term);
    KC_AppListTerminals();
    session->term = -1; session->state = EKC_Ship_Dormant; Frame();
    KC_DeskWakeShips("unknown:1,"); Frame();
    TEST_Expect("restart: a ship that is gone wakes nothing", session->state == EKC_Ship_Dormant && !KC_SpaceCockpitShown(0));
    KC_DeskWakeShips(ships); Frame();
    TEST_Expect("restart: Claude Code and the cockpit are back", session->term >= 0 && APP.terms[session->term].running && KC_SpaceCockpitShown(0));
    char executable[KC_PATH_MAX];
    snprintf(executable, sizeof(executable), "%s", APP.executable);
    snprintf(APP.executable, sizeof(APP.executable), "%s/none", base);
    KC_AppRestart();
    TEST_Expect("restart: without an executable the IDE goes on", !APP.quit && !APP.restart && APP.status_error);
    snprintf(APP.executable, sizeof(APP.executable), "%s", executable);
    KC_AppRestart();
    TEST_Expect("restart: it quits to start again", APP.quit && APP.restart);
    APP.quit = APP.restart = false;
    // From a checkout: its build first, and only a good one restarts
    char make[2000];
    snprintf(make, sizeof(make), "cd '%s' && mkdir -p co/run co/bin/dbg-linux && printf 'echo one; echo \"a.c:1: error: bad\"; exit 1\\n' > co/run/build-linux.sh"
        " && : > co/bin/dbg-linux/kairos-commander && chmod +x co/bin/dbg-linux/kairos-commander", base);
    TEST_Expect("a checkout with a build that fails", system(make) == 0);
    snprintf(APP.executable, sizeof(APP.executable), "%s/co/bin/dbg-linux/kairos-commander", base);
    KC_AppRestart();
    TEST_Expect("restart: it builds first", APP.rebuild.running && !APP.quit);
    for (double until = RealTime() + 5; APP.rebuild.running && RealTime() < until;) Frame();
    TEST_Expect("restart: a failed build leaves the IDE, with its error", !APP.rebuild.running && !APP.quit && !APP.restart
        && APP.status_error && strstr(APP.status, ": a.c:1: error: bad") != NULL);
    snprintf(make, sizeof(make), "echo 'exit 0' > '%s/co/run/build-linux.sh'", base);
    TEST_Expect("a build that works", system(make) == 0);
    KC_AppRestart();
    for (double until = RealTime() + 5; APP.rebuild.running && RealTime() < until;) Frame();
    TEST_Expect("restart: built, it quits to start again", APP.quit && APP.restart);
    APP.quit = APP.restart = false;
    KC_ProcFree(&APP.rebuild);
    snprintf(APP.executable, sizeof(APP.executable), "%s", executable);
    TestHandover();
    TestShipRestart(repo);
    snprintf(APP.executable, sizeof(APP.executable), "%s", executable);
    TEST_Expect("sessions are saved", KC_SessionsSave(APP.sessions, APP.session_count));
}

// A touch of a key of the on-screen keyboard
static void Tap(const char *label)
{
    Rectangle key = KC_KeyboardKeyShape(label);
    TEST_Expect(label, key.width > 0);
    TEST_Click(Center(key)); Frame();
    Frame();
}

// Steam Deck mode: the keyboard shows for the field being written, types in
// it without taking its focus, and goes to the other side of a field it covers
static void TestKeyboard(void)
{
    APP.settings.deck_mode = true;
    GUI_SetFocus(NULL); Frames(2);
    TEST_Expect("nothing to write: no keyboard", !KC_KeyboardShown());
    KC_SpaceOpenNewShip(project); Frames(2);
    SPACE.new_prompt[0] = '\0';
    KC_KEYS.physical = false; Frames(2);
    TEST_Expect("New ship's prompt: the keyboard, at the bottom", KC_KeyboardShown() && KC_KeyboardShape().y > 400);
    Tap("Shift"); Tap("h"); Tap("o"); Tap("l"); Tap("´"); Tap("a"); Tap("Space"); Tap("ñ"); Tap("Shift"); Tap("Enter"); Tap("#+="); Tap("{");
    TEST_ExpectString("its keys type in the prompt", SPACE.new_prompt, "Holá ñ\n{");
    TEST_Expect("which keeps the focus", GUI_IsFocused(SPACE.new_prompt));
    Tap("Erase"); Tap("Erase");
    TEST_ExpectString("Erase erases", SPACE.new_prompt, "Holá ñ");
    TEST_Drag(Center(KC_KeyboardKeyShape("Erase")));
    TEST_IN.mouse_pressed = true; Frame();
    Frames(60);
    TEST_Release(); Frames(2);
    TEST_ExpectString("held, it repeats", SPACE.new_prompt, "");
    Tap("abc"); Tap("x"); Tap("Ctrl"); Tap("a"); Tap("y");
    TEST_ExpectString("Ctrl goes with the next key: select all, replaced", SPACE.new_prompt, "y");
    Tap("Move");
    TEST_Expect("Move: to the top", KC_KeyboardShape().y == 0);
    Tap("Hide");
    TEST_Expect("Hide puts it away, the focus stays", !KC_KeyboardShown() && GUI_IsFocused(SPACE.new_prompt));
    // A field down there: the keyboard at the top
    GUI_Window *window = GUI_GetWindow(KC_NEW_SHIP_ID);
    float y = window->shape.y;
    window->shape.y = 400; Frames(2);
    TEST_Click(Center(KC_KB.field)); Frames(3);
    TEST_Expect("a click shows it again, not over the field", KC_KeyboardShown() && KC_KeyboardShape().y == 0);
    window->shape.y = y;
    TEST_Type("z"); Frames(2);
    TEST_Expect("typing on a real keyboard puts it away", !KC_KeyboardShown());
    GUI_SetFocus(SPACE.new_name); Frames(2);
    TEST_Expect("another field shows it again (Steam's Space or its keyboard typed before)", KC_KeyboardShown());
    KC_SettingsSave(&APP.settings);
    KC_Settings saved;
    KC_SettingsLoad(&saved);
    TEST_Expect("the mode is kept in settings.ini", saved.deck_mode && saved.keyboard_opacity == 0.75f);
    APP.settings.deck_mode = false; Frame();
}

// R1 turns Steam Deck mode on and off, and the menu bar tells what is between
// the gamepad and the IDE. Under Steam's Desktop layout R1 arrives as Alt alone
static void PadAlt(int other)
{
    TEST_IN.keys_held[0] = KEY_LEFT_ALT;
    TEST_IN.keys_held[1] = other;
    TEST_IN.key_held_count = other != 0 ? 2 : 1; Frame();
    TEST_IN.key_held_count = 0; Frames(2);
}

static void TestGamepad(void)
{
    APP.settings.deck_mode = false;
    KC_PAD.probe        = (KC_Gamepad){ .deck = true, .steam_input = true };
    KC_PAD.probed       = true;
    KC_PAD.probed_at    = 1e9;      // What the test says, not this machine's
    Frame();
    TEST_Expect("the bar says Deck off, short; its detail Steam Input's Desktop layout", strcmp(KC_PadStatus(), "Deck off") == 0
        && strstr(KC_PadDetail(), "Steam Input: Desktop layout") != NULL);
    PadAlt(0);
    TEST_Expect("R1 as Alt alone: Steam Deck mode on", APP.settings.deck_mode && strcmp(KC_PadStatus(), "Deck ON") == 0);
    PadAlt(KEY_TAB);
    TEST_Expect("Alt+Tab is not R1", APP.settings.deck_mode);
    PadAlt(0);
    TEST_Expect("R1 again: off", !APP.settings.deck_mode);
    KC_PAD.probe.by_steam = true; Frame();
    PadAlt(0);
    TEST_Expect("started by Steam, its layout: Alt is Alt", !APP.settings.deck_mode && strstr(KC_PadDetail(), "game layout") != NULL);
    KC_PAD.probe = (KC_Gamepad){ 0 };
    TEST_PAD = true; Frame();
    TEST_Expect("a gamepad without Steam Input", strstr(KC_PadDetail(), "Gamepad, no Steam Input") != NULL);
    TEST_PAD_R1 = true; Frame();
    TEST_PAD_R1 = false; Frame();
    TEST_Expect("the gamepad's R1: on", APP.settings.deck_mode);
    TEST_PAD = false; Frame();
    TEST_Expect("no gamepad", strstr(KC_PadDetail(), "No gamepad") != NULL);
    Vector2 state = { GetScreenWidth() - KC_CLOCK_HALF_W - KC_CLOCK_TIME_W - KC_PAD_W / 2.0f, KC_MENU_H / 2.0f };
    TEST_IN.mouse = state; Frame();
    TEST_Click(state); Frame();
    TEST_Release(); Frame();
    KC_Settings saved;
    KC_SettingsLoad(&saved);
    TEST_Expect("a click on the bar's state: off, kept", !APP.settings.deck_mode && !saved.deck_mode);
    KC_PAD.probed = false;
}

// F11: the window manager's fullscreen, and the window as it was after it. The
// manager answers in its own time
static bool FillsMonitor(void)
{
    int monitor = GetCurrentMonitor();
    return GetScreenWidth() == GetMonitorWidth(monitor) && GetScreenHeight() == GetMonitorHeight(monitor)
        && GetRenderWidth() == GetScreenWidth() && GetRenderHeight() == GetScreenHeight();
}
static bool IsSmall(void)       { return GetScreenWidth() == 1000 && GetScreenHeight() == 640; }
static void TestFullscreen(void)
{
    Rectangle after;
    bool maximized;
    TEST_Expect("keeping the focus is the default", APP.settings.keep_focus);
    SetWindowSize(1000, 640);
    WaitFor(IsSmall, 3);
    TEST_Key(KEY_F11); Frame();
    TEST_Expect("F11: fullscreen, at the monitor's size", WaitFor(FillsMonitor, 3) && KC_FULL.on);
    // GLFW's does not follow a monitor that changes
    TEST_Expect("the window manager's, not GLFW's", !IsWindowFullscreen());
    KC_DeskWindowShape(&after, &maximized);
    TEST_Expect("the window's own size is the one kept", after.width == 1000 && after.height == 640);
    KC_Settings saved;
    KC_SettingsLoad(&saved);
    TEST_Expect("settings.ini has it", saved.fullscreen && saved.keep_focus);
    // A monitor larger than those of the start
    UnloadRenderTexture(gui_state.buffer);
    gui_state.buffer = LoadRenderTexture(640, 400);
    Frame();
    TEST_Expect("the GUI's buffer grows with the window", gui_state.buffer.texture.width >= GetScreenWidth() && gui_state.buffer.texture.height >= GetScreenHeight());
    TEST_Key(KEY_F11); Frame();
    TEST_Expect("F11 again: the window as before", WaitFor(IsSmall, 3) && !KC_FULL.on);
    SetWindowSize(1280, 800);
    WaitFor(FillsMonitor, 3);
}

// New ship's prompt: Enter launches, Shift+Enter is a new line
static void TestNewShipEnter(void)
{
    int count = APP.session_count;
    KC_SpaceOpenNewShip("/no/such/project"); Frames(2);
    SPACE.new_name[0] = SPACE.new_prompt[0] = '\0'; Frame();
    TEST_Type("one"); Frame();
    Press(KEY_LEFT_SHIFT, KEY_ENTER); Frame();
    TEST_Type("two"); Frame();
    TEST_ExpectString("Shift+Enter is a new line", SPACE.new_prompt, "one\ntwo");
    Press(0, KEY_ENTER); Frame();
    TEST_Expect("Enter without a project: no ship, the dialog stays", APP.session_count == count && !GUI_GetWindow(KC_NEW_SHIP_ID)->minimized);
    TEST_Type("!"); Frame();
    TEST_ExpectString("the prompt and its caret as they were", SPACE.new_prompt, "one\ntwo!");
    // The Enter that chooses the project in the launcher
    GUI_MinimizeWindow(KC_NEW_SHIP_ID); Frame();
    KC_LauncherFor(false);
    KC_DeskOpenLauncher(true); Frames(2);
    snprintf(APP.launcher_path, sizeof(APP.launcher_path), "%s", project);
    GUI_SetFocus(APP.launcher_path); Frame();
    Press(0, KEY_ENTER); Frames(2);
    TEST_ExpectString("Enter in the launcher chooses the project", SPACE.new_repo, project);
    TEST_Expect("and does not launch yet", APP.session_count == count && !GUI_GetWindow(KC_NEW_SHIP_ID)->minimized);
    TEST_ExpectString("nor touches the prompt", SPACE.new_prompt, "one\ntwo!");
    Press(0, KEY_ENTER); Frame();
    TEST_Expect("Enter launches", APP.session_count == count + 1 && GUI_GetWindow(KC_NEW_SHIP_ID)->minimized && SPACE.new_prompt[0] == '\0');
    if (APP.session_count > count) TEST_ExpectString("with the prompt, without that Enter", APP.sessions[count].prompt, "one\ntwo!");
}

// Rename, in a cockpit: the ship's name, nothing else of it
static void TestRename(void)
{
    KC_Session *session = &APP.sessions[0];
    char old[sizeof(session->name)], branch[sizeof(session->branch)];
    snprintf(old, sizeof(old), "%s", session->name);
    snprintf(branch, sizeof(branch), "%s", session->branch);
    KC_SpaceOpenCockpit(0); Frames(3);
    Click(KC_SpaceButtonRect(0, EKC_Button_Rename)); Frames(2);
    TEST_Expect("Rename opens with the name, the keyboard in it", !GUI_GetWindow(KC_RENAME_ID)->minimized && GUI_IsFocused(SPACE.rename_text)
        && strcmp(SPACE.rename_text, old) == 0);
    snprintf(SPACE.rename_text, sizeof(SPACE.rename_text), "  ");
    Press(0, KEY_ENTER); Frame();
    TEST_Expect("not without a name", !GUI_GetWindow(KC_RENAME_ID)->minimized && strcmp(session->name, old) == 0);
    snprintf(SPACE.rename_text, sizeof(SPACE.rename_text), "%s", APP.sessions[1].name);
    Press(0, KEY_ENTER); Frame();
    TEST_Expect("nor another ship's", !GUI_GetWindow(KC_RENAME_ID)->minimized && strcmp(session->name, old) == 0);
    TEST_Expect("nor a commander's", !KC_AppRenameSession(0, "Comandante") && strcmp(session->name, old) == 0 && !session->commander);
    snprintf(SPACE.rename_text, sizeof(SPACE.rename_text), " Menú nuevo ");
    TEST_Click(Center(SPACE.rename_ok)); Frames(2);
    TEST_ExpectString("renamed", session->name, "Menú nuevo");
    TEST_Expect("the dialog away, its branch as it was", GUI_GetWindow(KC_RENAME_ID)->minimized && strcmp(session->branch, branch) == 0);
    KC_AppSaveSessions();
    static KC_Session saved[KC_MAX_SESSIONS];
    int count = 0;
    KC_SessionsLoad(saved, &count);
    TEST_Expect("kept in sessions.ini", count > 0 && strcmp(saved[0].name, "Menú nuevo") == 0);
    for (int i = 0; i < count; i++) KC_SessionFree(&saved[i]);
    KC_SpaceOpenRename(0); Frames(2);
    TEST_Type("x"); Frame();
    TEST_ExpectString("what is written replaces the name", SPACE.rename_text, "x");
    Press(0, KEY_ESCAPE); Frame();
    TEST_Expect("Escape: as it was", GUI_GetWindow(KC_RENAME_ID)->minimized && strcmp(session->name, "Menú nuevo") == 0 && KC_SpaceCockpitShown(0));
    KC_AppRenameSession(0, old); Frame();
}

// cat repeats a line when its Enter arrives
static bool ClaudeRepeats(void)
{
    static char screen[1 << 16];
    KC_Terminal *term = &APP.terms[APP.sessions[0].term];
    KC_TermText(term, -term->sb_count, 0, term->rows - 1, term->cols - 1, screen, sizeof(screen));
    const char *first = strstr(screen, "Arregla el menú.");
    return first != NULL && strstr(first + 1, "Arregla el menú.") != NULL;
}

// Options > Wake ships when the limit resets: a ship whose turn the plan's
// limit stopped is told to go on once its status line says it reset
static bool LimitStopped(void) { return APP.sessions[0].limit_stop > 0; }
static bool LimitWoken(void)   { return APP.sessions[0].outbox_state != EKC_Outbox_Empty; }
static void TestWakeAfterLimit(void)
{
    KC_Session *session = &APP.sessions[0];
    KC_SessionOutboxClear(session);
    session->hangar = false;
    APP.settings.wake_after_limit = false;
    HookEvent(session, "{\"hook_event_name\":\"StopFailure\",\"error\":\"rate_limit\",\"last_assistant_message\":\"API Error: Rate limit reached\"}");
    TEST_Expect("StopFailure rate_limit: stopped at the limit", WaitFor(LimitStopped, 3) && session->state == EKC_Ship_Waiting);
    // As if it had stopped an hour ago, and the five hours reset two minutes ago
    long now = (long)time(NULL);
    session->limit_stop = now - 3600;
    char json[256];
    snprintf(json, sizeof(json), "{\"rate_limits\":{\"five_hour\":{\"used_percentage\":100,\"resets_at\":%ld},"
        "\"seven_day\":{\"used_percentage\":40,\"resets_at\":%ld}}}", now - 120, now + 86400);
    StatusLine(session, json);
    TEST_Expect("its status line is read", WaitFor(LimitAtReset, 3));
    Frames(2);
    TEST_Expect("off by default: it waits for you", session->outbox_state == EKC_Outbox_Empty && session->limit_stop > 0);
    Vector2 options = { KC_MENU_BUTTON_W + 48, KC_MENU_H / 2.0f }, item = { options.x, KC_MENU_H + KC_ROW_H * 8.5f };
    TEST_IN.mouse = options; Frame();
    TEST_Click(options); Frame();
    TEST_Release(); Frame();
    TEST_IN.mouse = item; Frame();
    TEST_Click(item); Frame();
    TEST_Release(); Frame();
    KC_Settings kept;
    KC_SettingsLoad(&kept);
    TEST_Expect("Options turns it on, kept in settings.ini", APP.settings.wake_after_limit && kept.wake_after_limit);
    TEST_Expect("on: the reset wakes it", WaitFor(LimitWoken, 3));
    TEST_ExpectString("to go on with its task", session->outbox, KC_LIMIT_WAKE_TEXT);
    TEST_Expect("once", session->limit_stop == 0);
    // A reset not told yet: nothing
    KC_SessionOutboxClear(session);
    session->limit_stop = now + 10;
    Frames(2);                          // It is checked every frame
    TEST_Expect("not before a reset after its stop", session->outbox_state == EKC_Outbox_Empty && session->limit_stop > 0);
    session->limit_stop = 0;
    APP.settings.wake_after_limit = false;
    KC_SettingsSave(&APP.settings);
}

static bool VoiceIdle(void)      { return SPACE.voice.state == EKC_Voice_Idle; }
static bool VoiceDeaf(void)      { return KC_SpaceVoiceDeaf(); }
static bool VoiceHeard(void)     { return SPACE.voice.blocks > 30; }
static bool VoiceRecords(void)   { return SPACE.voice.blocks > 10; }     // The stand-in recorder has written

// Talk in the Tasks tab: into its field, kept only with Keep
static void TestTalkTasks(void)
{
    const char *repo = APP.sessions[0].repo;
    GUI_RestoreWindow(KC_ORBIT_ID); GUI_RaiseWindow(KC_ORBIT_ID);
    snprintf(SPACE.backlog_repo, sizeof(SPACE.backlog_repo), "%s", repo);
    SPACE.orbit_tab = 3; Frames(2);
    KC_BacklogProject *list = KC_BacklogProjectOf(&APP.backlog, repo, true);
    list->manual = true;            // Nothing goes to a ship by itself here
    int count = list->count;
    SPACE.backlog_input[0] = '\0';
    Click(SPACE.backlog_talk_rect); Frames(2);
    TEST_Expect("the Tasks tab's Talk listens", SPACE.voice.state == EKC_Voice_Recording && SPACE.voice_ship == KC_TALK_BACKLOG);
    WaitFor(VoiceRecords, 3);
    Click(SPACE.backlog_add_rect);
    TEST_Expect("Keep waits for what is being said", list->count == count);
    Click(SPACE.backlog_talk_rect);
    TEST_Expect("again: it writes", WaitFor(VoiceIdle, 3));
    TEST_ExpectString("into the Tasks field", SPACE.backlog_input, "Arregla el menú.");
    TEST_Expect("not kept until Keep", list->count == count);
    Click(SPACE.backlog_add_rect);
    TEST_Expect("Keep keeps it", list->count == count + 1 && strcmp(list->tasks[count], "Arregla el menú.") == 0);
    KC_BacklogTake(&APP.backlog, repo, count, NULL, 0);
    Click(SPACE.backlog_talk_rect); Frames(2);
    SPACE.orbit_tab = 0; Frames(2);
    TEST_Expect("another tab: nobody listens", VoiceIdle());
    list->manual = false;
    SPACE.backlog_repo[0] = '\0';
}

// Talk in a cockpit, its field or Claude Code's prompt: written, not sent
static void TestTalkCockpit(void)
{
    KC_Session *session = &APP.sessions[0];
    KC_Cockpit *cockpit = &SPACE.cockpits[0];
    KC_SpaceOpenCockpit(0); KC_SpaceSetScreen(0, 1); Frames(3);
    KC_SessionOutboxClear(session);
    cockpit->input[0] = '\0';
    Click(cockpit->talk_rect); Frames(2);
    TEST_Expect("a cockpit's Talk listens", SPACE.voice.state == EKC_Voice_Recording && SPACE.voice_ship == 0);
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("one at a time", SPACE.voice.state == EKC_Voice_Recording && SPACE.voice_ship == 0);
    WaitFor(VoiceRecords, 3);
    Click(cockpit->talk_rect);
    TEST_Expect("it writes", WaitFor(VoiceIdle, 3));
    TEST_ExpectString("in the conversation's field", cockpit->input, "Arregla el menú.");
    TEST_Expect("not sent", session->outbox_state == EKC_Outbox_Empty);
    cockpit->input[0] = '\0';

    session->state = EKC_Ship_Waiting;
    KC_SpaceSetScreen(0, 2); Frames(3);
    TEST_Expect("Claude Code's screen has Talk and Send under it", cockpit->embedded
        && cockpit->talk_rect.y >= cockpit->screen_rect.y + cockpit->screen_rect.height && cockpit->send_rect.y == cockpit->talk_rect.y);
    Click(cockpit->talk_rect); WaitFor(VoiceRecords, 3);
    Click(cockpit->talk_rect);
    TEST_Expect("what was said is in Claude Code's prompt", WaitFor(VoiceIdle, 3) && ClaudeShows("Arregla el menú.", 3));
    TEST_Expect("the field stays empty", cockpit->input[0] == '\0');
    TEST_Expect("not sent yet", !ClaudeRepeats());
    Click(cockpit->send_rect); Frames(2);
    TEST_Expect("Send gives it its Enter", WaitFor(ClaudeRepeats, 3));
    KC_SessionApplyEvent(session, "{\"hook_event_name\":\"PreToolUse\",\"tool_name\":\"AskUserQuestion\",\"tool_input\":{\"questions\":[{\"question\":\"Which?\"}]}}");
    APP.status[0] = '\0';
    Click(cockpit->talk_rect); Frames(2);
    TEST_Expect("Talk at a question: answer it first, what is said may not arrive", APP.status_error
        && strstr(APP.status, "answer it first") != NULL && strstr(APP.status, "may not arrive") != NULL);
    WaitFor(VoiceRecords, 3);
    Click(cockpit->talk_rect);
    TEST_Expect("not into a question of its", WaitFor(VoiceIdle, 3));
    TEST_ExpectString("it waits in the field", cockpit->input, "Arregla el menú.");
    Click(cockpit->send_rect); Frames(2);
    TEST_Expect("Send queues it, the question not answered", cockpit->input[0] == '\0' && session->outbox_state == EKC_Outbox_Queued
        && strcmp(session->outbox, "Arregla el menú.") == 0);
    KC_SessionOutboxClear(session);
    KC_SessionApplyEvent(session, "{\"hook_event_name\":\"PostToolUse\",\"tool_name\":\"AskUserQuestion\"}");
    TEST_Expect("answered, it is no question any more", !session->question);
    session->state = EKC_Ship_Waiting;
    Click(cockpit->talk_rect); Frames(2);
    KC_SpaceCloseCockpit(0); Frames(2);
    TEST_Expect("the cockpit away: nobody listens", VoiceIdle());
}

// New ship's Talk: a click listens, another writes it in the prompt
static void TestTalk(void)
{
    setenv("KC_VOICE", "/no/such/directory", 1);
    KC_SpaceOpenNewShip(project); Frames(2);
    snprintf(SPACE.new_prompt, sizeof(SPACE.new_prompt), "First");
    TEST_Click(Center(SPACE.talk_rect)); Frames(2);
    TEST_Expect("without whisper.cpp, Talk says how to install it", VoiceIdle() && strstr(SPACE.voice.error, "build-voice.sh") != NULL);
    char voice[300], path[400];
    snprintf(voice, sizeof(voice), "%s/voice", base);
    mkdir(voice, 0755);
    static const char *files[3][2] = {
        { "record", "#!/bin/sh\ntrap 'exit 1' INT\nfor f; do :; done\nhead -c 200000 ${KC_TEST_SOUND:-/dev/urandom} > \"$f\"\nwhile :; do sleep 0.02; done\n" },
        { "whisper-cli", "#!/bin/sh\nfor f; do :; done\nprintf ' Arregla el menú.\\n' > \"$f.txt\"\n" },
        { "model.bin", "model" },
    };
    for (int i = 0; i < 3; i++) {
        snprintf(path, sizeof(path), "%s/%s", voice, files[i][0]);
        FILE *file = fopen(path, "w");
        fputs(files[i][1], file);
        fclose(file);
        chmod(path, 0755);
    }
    setenv("KC_VOICE", voice, 1);
    TEST_Click(Center(SPACE.talk_rect)); Frames(2);
    TEST_Expect("Talk listens", SPACE.voice.state == EKC_Voice_Recording);
    WaitFor(VoiceRecords, 3);
    TEST_Click(Center(SPACE.talk_rect)); Frame();
    TEST_Expect("again: it writes", SPACE.voice.state != EKC_Voice_Recording && WaitFor(VoiceIdle, 3));
    Frames(2);
    TEST_Expect("the prompt had text: it asks, nothing written over it", SPACE.voice_choose && strcmp(SPACE.new_prompt, "First") == 0
        && GUI_OverlayOpenedBy(&SPACE.voice_choose));
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("no Talk until it is chosen", VoiceIdle() && APP.status_error && strstr(APP.status, "Choose first") != NULL);
    Click(SPACE.choose_add_rect); Frames(2);
    TEST_ExpectString("Add: what was said, after what there was", SPACE.new_prompt, "First Arregla el menú.");
    TEST_Expect("the question gone", !SPACE.voice_choose && !GUI_OverlayOpenedBy(&SPACE.voice_choose));
    TEST_Expect("the recording is not kept", access(SPACE.voice.file, F_OK) != 0);
    // 5 s of silence, and the same after some words
    snprintf(path, sizeof(path), "%s/silence.raw", voice);
    FILE *sound = fopen(path, "w");
    for (int i = 0; i < 160000; i++) fputc(0, sound);
    fclose(sound);
    setenv("KC_TEST_SOUND", path, 1);
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("nothing heard: Talk says so while it listens", WaitFor(VoiceDeaf, 3));
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("and it writes nothing", WaitFor(VoiceIdle, 3) && strstr(SPACE.voice.error, "Not heard") != NULL);
    snprintf(path, sizeof(path), "%s/words.raw", voice);
    sound = fopen(path, "w");
    for (int i = 0; i < 40000; i++) fputc(i * 7919 % 251, sound);
    for (int i = 0; i < 160000; i++) fputc(0, sound);
    fclose(sound);
    setenv("KC_TEST_SOUND", path, 1);
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("a pause after words is not the microphone", WaitFor(VoiceHeard, 3) && SPACE.voice.loud > 0 && !KC_SpaceVoiceDeaf());
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("and they are written", WaitFor(VoiceIdle, 3) && SPACE.voice.error[0] == '\0');
    Frames(2);
    Click(SPACE.choose_new_rect); Frames(2);
    TEST_ExpectString("Only the new: instead of what there was", SPACE.new_prompt, "Arregla el menú.");
    snprintf(SPACE.new_prompt, sizeof(SPACE.new_prompt), "First Arregla el menú.");
    setenv("KC_TEST_SOUND", "/dev/zero", 1);
    KC_SpaceTalk(KC_TALK_NEW_SHIP); WaitFor(VoiceRecords, 3);
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    TEST_Expect("silence: it says so, and no made up words", WaitFor(VoiceIdle, 3) && strstr(SPACE.voice.error, "Not heard") != NULL
        && strcmp(SPACE.new_prompt, "First Arregla el menú.") == 0);
    unsetenv("KC_TEST_SOUND");
    KC_SpaceTalk(KC_TALK_NEW_SHIP); Frame();
    GUI_MinimizeWindow(KC_NEW_SHIP_ID); Frame();
    TEST_Expect("the window away: nobody listens", VoiceIdle());
    SPACE.new_prompt[0] = '\0';
    KC_SpaceOpenNewShip(project); Frames(2);
    KC_SpaceTalk(KC_TALK_NEW_SHIP); WaitFor(VoiceRecords, 3);
    KC_SpaceTalk(KC_TALK_NEW_SHIP);
    GUI_MinimizeWindow(KC_NEW_SHIP_ID); Frame();
    TEST_Expect("what was already said is written", WaitFor(VoiceIdle, 3));
    TEST_ExpectString("and waits in the prompt", SPACE.new_prompt, "Arregla el menú.");
    SPACE.new_prompt[0] = '\0';
    TestTalkCockpit();
    TestTalkTasks();
    unsetenv("KC_VOICE");
}

static void TestExplorerPrompts(void)
{
    char path[1024];
    snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s/src", project);
    KC_ExplorerOpenPrompt(EKC_Prompt_NewFile);
    Frame();
    TEST_Expect("the name field has the focus", GUI_CTX.temp->control_focus_ptr == APP.prompt_text);
    TEST_Type("b.c"); Frame();
    TEST_Key(KEY_ENTER); Frame();
    snprintf(path, sizeof(path), "%s/src/b.c", project);
    TEST_Expect("Enter creates the file", access(path, F_OK) == 0);
    TEST_Expect("and opens it", KC_AppFindDoc(path) >= 0);
    // Deleting a directory with files is refused
    snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s/src", project);
    KC_ExplorerOpenPrompt(EKC_Prompt_Delete);
    Frame();
    KC_ExplorerConfirm();
    snprintf(path, sizeof(path), "%s/src", project);
    TEST_Expect("a directory with files is not deleted", access(path, F_OK) == 0);
}

// WCAG's contrast of two colors, from 1 to 21
static float Luminance(Color color)
{
    float rgb[3] = { color.r / 255.0f, color.g / 255.0f, color.b / 255.0f };
    for (int i = 0; i < 3; i++) rgb[i] = rgb[i] <= 0.04045f ? rgb[i] / 12.92f : powf((rgb[i] + 0.055f) / 1.055f, 2.4f);
    return 0.2126f * rgb[0] + 0.7152f * rgb[1] + 0.0722f * rgb[2];
}

static float Contrast(Color a, Color b)
{
    float la = Luminance(a), lb = Luminance(b);
    return (fmaxf(la, lb) + 0.05f) / (fminf(la, lb) + 0.05f);
}

// Every text of the IDE's colors is read on its controls, and alone on the
// light windows and the dark ones
static void TestContrast(void)
{
    static const EGUI_ThemeColor used[] = {
        EGUI_ThemeColor_Gray, EGUI_ThemeColor_Green, EGUI_ThemeColor_Red, EGUI_ThemeColor_Orange,
        EGUI_ThemeColor_Abstractica, EGUI_ThemeColor_KairosEditor, EGUI_ThemeColor_KairosSky,
        KC_LOOK_TITLE_LIGHT, KC_LOOK_TITLE_DARK, KC_LOOK_TITLE_GOLD,
    };
    static const EGUI_ThemeColor surfaces[] = { KC_LOOK_WINDOWS, KC_LOOK_EDITOR, KC_LOOK_MENU };
    for (size_t i = 0; i < sizeof(used) / sizeof(used[0]); i++) {
        GUI_ThemeColors colors  = GUI_GetThemeColors(used[i]);
        float lowest            = fminf(Contrast(colors.tx_color_0, colors.bg_color_2), Contrast(colors.tx_color_0, colors.bg_color_3));
        TEST_Expect(TextFormat("controls of theme %d are readable (%.1f:1)", used[i], lowest), lowest >= 4.5f);
        for (size_t k = 0; i < 5 && k < sizeof(surfaces) / sizeof(surfaces[0]); k++) {
            Color text      = GUI_GetThemeColors(KC_TextTheme(surfaces[k], used[i])).tx_color_0;
            float contrast  = Contrast(text, GUI_GetThemeColors(surfaces[k]).bg_color_1);
            TEST_Expect(TextFormat("text of theme %d is readable on %d (%.1f:1)", used[i], surfaces[k], contrast), contrast >= 4.5f);
        }
    }
    // The hangar's headings, days and states: read on the light windows, and
    // the states each in a color of its own, none the plain text's
    Color window_bg = GUI_GetThemeColors(KC_LOOK_WINDOWS).bg_color_1, plain = GUI_GetThemeColors(KC_LOOK_WINDOWS).tx_color_0;
    Color hangar[EKC_Ship_Count + 2] = { KC_HANGAR_HEAD, KC_HANGAR_DAY };
    memcpy(hangar + 2, KC_HANGAR_STATES, sizeof(KC_HANGAR_STATES));
    for (int i = 0; i < EKC_Ship_Count + 2; i++) {
        float contrast = Contrast(hangar[i], window_bg);
        TEST_Expect(TextFormat("hangar color %d is readable (%.1f:1)", i, contrast), contrast >= 4.5f);
        TEST_Expect(TextFormat("hangar color %d is not the plain text's", i), !ColorIsEqual(hangar[i], plain));
        for (int k = 2; k < i; k++)
            if (i >= 2) TEST_Expect(TextFormat("states %d and %d differ", k - 2, i - 2), !ColorIsEqual(hangar[i], hangar[k]));
    }
    // Title bars: white on dark; what is inside keeps the window's own colors
    static const EGUI_ThemeColor titles[] = { KC_LOOK_TITLE_LIGHT, KC_LOOK_TITLE_DARK, KC_LOOK_TITLE_GOLD };
    static const EGUI_ThemeColor inside[] = { KC_LOOK_WINDOWS, KC_LOOK_EDITOR, KC_LOOK_WINDOWS };
    for (int i = 0; i < 3; i++) {
        GUI_ThemeColors title   = GUI_GetThemeColors(titles[i]);
        float lowest            = fminf(Contrast(title.tx_color_0, title.bg_color_2), Contrast(title.tx_color_0, title.bg_color_3));
        TEST_Expect(TextFormat("title bar %d is white on dark (%.1f:1)", i, lowest), ColorIsEqual(title.tx_color_0, WHITE) && lowest >= 4.5f);
        GUI_Window window       = { .colors = titles[i] };
        EGUI_ThemeColor before  = GUI_GetThemeColor();
        KC_WindowSurface(&window);
        TEST_Expect("a window's contents keep their colors", GUI_GetThemeColor() == inside[i]);
        GUI_SetThemeColors(before);
    }
}

// The land behind the windows: its art loads; the same seed makes the same
// land, seen from a room; it is in the palette's 256 colors, sober ones (a
// grey-blue sky, warm wood and rock, nothing vivid); only the sky and the
// water move; the desk's is made for the screen's size
static bool LandInPalette(const KC_Land *land)
{
    for (int i = 0; i < land->width * land->height; i++) {
        bool found = false;
        for (int j = 0; j < 256 && !found; j++) found = ColorIsEqual(land->pixels[i], land->palette[j]);
        if (!found) return false;
    }
    return true;
}

static void TestWallpaper(void)
{
    static KC_Land land, same;
    TEST_Expect("the land's art loads", KC_LandLoad(&land, KC_LAND_DIR) && KC_LandLoad(&same, KC_LAND_DIR));
    TEST_Expect("with its giant planet and the room it is seen from", land.planet.data != NULL && land.planet.width > 60 && land.room.height >= 300);
    KC_LandMake(&land, 320, 200, 7);
    KC_LandMake(&same, 320, 200, 7);
    TEST_Expect("a frame is made", KC_LandFrame(&land, 1.0) && KC_LandFrame(&same, 1.0));
    TEST_Expect("and not again in the same step", !KC_LandFrame(&land, 1.0 + 0.01));
    TEST_Expect("the same land for the same seed", memcmp(land.pixels, same.pixels, 320 * 200 * sizeof(Color)) == 0);
    TEST_Expect("in the palette's 256 colors", LandInPalette(&land));
    int sky = 0, warm = 0, vivid = 0, n = 320 * 200;
    for (int i = 0; i < n; i++) {
        Color c = land.pixels[i];
        int high = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b), low = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
        if (c.b > c.r + 15 && c.b >= c.g)   sky++;
        if (c.r > c.b + 30)                 warm++;
        if (high - low > 150)               vivid++;
    }
    TEST_Expect(TextFormat("sober colors, as Budokan's: sky %d, wood and rock %d, vivid %d", sky, warm, vivid),
        sky > n / 12 && warm > n / 10 && vivid < n / 100);
    // Later: clouds drifted, the water cycled; the ground and its things stayed
    KC_LandFrame(&same, 7.5);
    int moved_sky = 0, moved_water = 0, moved_else = 0;
    for (int i = 0; i < 320 * 200; i++) {
        if (ColorIsEqual(land.pixels[i], same.pixels[i])) continue;
        if (land.water[i])                  moved_water++;
        else if (i / 320 < land.horizon)    moved_sky++;
        else                                moved_else++;
    }
    TEST_Expect(TextFormat("the clouds drift (%d) and the water shimmers (%d), nothing else moves (%d)", moved_sky, moved_water, moved_else),
        moved_sky > 0 && moved_water > 0 && moved_else == 0);
    KC_LandFree(&land);
    KC_LandFree(&same);
    int pixel = KC_LandPixel(&APP.land, GetScreenWidth());
    TEST_Expect("the desk's is made for the screen, its pixels KC_LandPixel big",
        APP.wallpaper.width == (GetScreenWidth() + pixel - 1) / pixel
        && APP.wallpaper.height == (GetScreenHeight() + pixel - 1) / pixel
        && APP.land.width == APP.wallpaper.width);
    TEST_Expect("no screen is as wide as the painted horizon: it is never repeated",
        KC_LandPixel(&APP.land, 1280) == KC_WALLPAPER_PIXEL
        && (3840 + KC_LandPixel(&APP.land, 3840) - 1) / KC_LandPixel(&APP.land, 3840) <= APP.land.backdrop.width
        && (2560 + KC_LandPixel(&APP.land, 2560) - 1) / KC_LandPixel(&APP.land, 2560) <= APP.land.backdrop.width);
}

// Options > Wallpaper: the land, or the Voronoi plates instead; kept in
// settings.ini
static void ClickOptions(int item)
{
    Vector2 options = { KC_MENU_BUTTON_W + 48, KC_MENU_H / 2.0f }, at = { options.x, KC_MENU_H + KC_ROW_H * (item + 0.5f) };
    TEST_IN.mouse = options; Frame();
    TEST_Click(options); Frame();
    TEST_Release(); Frame();
    TEST_IN.mouse = at; Frame();
    TEST_Click(at); Frame();
    TEST_Release(); Frame();
}

static void TestWallpaperOption(void)
{
    TEST_Expect("the land by default", APP.settings.land);
    ClickOptions(9);
    Frames(2);
    KC_Settings kept;
    KC_SettingsLoad(&kept);
    TEST_Expect("Options > Wallpaper: Voronoi, kept in settings.ini", !APP.settings.land && !kept.land);
    TEST_Expect("its plates drawn, for the screen", IsTextureValid(APP.plates) && APP.plates.width * 2 >= GetScreenWidth());
    ClickOptions(9);
    Frames(2);
    KC_SettingsLoad(&kept);
    TEST_Expect("and the land again", APP.settings.land && kept.land && IsTextureValid(APP.wallpaper));
}

// The commander: its button launches it, then opens its cockpit with the
// keyboard; its orders hide and bring back ships without taking it away
static bool CommanderUp(void)  { return APP.sessions[APP.session_count - 1].term >= 0 && SPACE.cockpits[APP.session_count - 1].embedded; }
static bool CommanderReady(void) { return APP.sessions[APP.session_count - 1].state == EKC_Ship_Ready; }
static bool CommanderWaits(void) { return APP.sessions[APP.session_count - 1].state == EKC_Ship_Waiting; }
static bool CommanderCost(void) { return KC_SessionCost(&APP.sessions[APP.session_count - 1]) == 1.25; }
static bool ShipAway(void)     { return APP.sessions[0].hangar; }
static bool ShipBack(void)     { return !APP.sessions[0].hangar; }
static bool ShipTold(void)     { return APP.sessions[0].outbox_state != EKC_Outbox_Empty; }

static int  orders_before;
static bool NewShipUp(void)    { int i = APP.session_count - 1; return i >= orders_before && APP.sessions[i].term >= 0; }
static bool LastParked(void)   { const KC_Session *ship = &APP.sessions[orders_before]; return ship->hangar && ship->parked; }

static void Order(const KC_Session *commander, const char *order)
{
    char name[96], path[KC_PATH_MAX];
    snprintf(name, sizeof(name), "sessions/%s/orders/one.txt", commander->id);
    KC_ConfigPath(name, path, sizeof(path));
    FILE *file = fopen(path, "w");
    TEST_Expect("its orders have a directory", file != NULL);
    if (file == NULL) return;
    fprintf(file, "%s\n", order);
    fclose(file);
}

// The Tasks tab: tasks kept per project in backlog.ini, Launch makes a ship
// of one, Auto gives the next to a free ship while the plan has room
static KC_BacklogProject *Backlog(void) { return KC_BacklogProjectOf(&APP.backlog, APP.sessions[0].repo, false); }
static bool BacklogTaken(void) { return Backlog() != NULL && Backlog()->count == 0; }

static void TestBacklog(void)
{
    KC_Session *ship = &APP.sessions[0];
    char path[600], text[600];
    KC_SpaceCloseCockpit(0); Frames(2);
    GUI_RestoreWindow(KC_ORBIT_ID); GUI_RaiseWindow(KC_ORBIT_ID);
    snprintf(SPACE.backlog_repo, sizeof(SPACE.backlog_repo), "%s", ship->repo);
    SPACE.orbit_tab = 3; Frames(2);
    Click(SPACE.backlog_auto_rect);
    TEST_Expect("Auto off: the tasks wait", Backlog() != NULL && Backlog()->manual);
    Click(SPACE.backlog_input_rect);
    TEST_Type("Write the docs"); Frame();
    TEST_Key(KEY_ENTER); Frame();
    TEST_Expect("Enter keeps the task", Backlog()->count == 1 && strcmp(Backlog()->tasks[0], "Write the docs") == 0 && SPACE.backlog_input[0] == '\0');
    TEST_Type("Fix the menu"); Frame();
    Click(SPACE.backlog_add_rect);
    TEST_Expect("and Keep", Backlog()->count == 2 && strcmp(Backlog()->tasks[1], "Fix the menu") == 0);
    Click(SPACE.backlog_up_rect[1]);
    TEST_ExpectString("^ moves it up", Backlog()->tasks[0], "Fix the menu");
    Click(SPACE.backlog_edit_rect[1]);
    TEST_Expect("Edit takes it back into the field", Backlog()->count == 1 && strcmp(SPACE.backlog_input, "Write the docs") == 0
        && GUI_IsFocused(SPACE.backlog_input));
    Click(SPACE.backlog_add_rect);
    snprintf(path, sizeof(path), "%s/config/kairos-commander/backlog.ini", base);
    FILE *file = fopen(path, "r");
    size_t length = file != NULL ? fread(text, 1, sizeof(text) - 1, file) : 0;
    if (file != NULL) fclose(file);
    text[length] = '\0';
    TEST_Expect("kept in the configuration, outside the project", strstr(text, "task = Fix the menu\ntask = Write the docs") != NULL
        && strstr(text, "auto = 0") != NULL);

    // A free ship: its turn ended, its tasks done, nothing uncommitted
    KC_SessionOutboxClear(ship);
    ship->state         = EKC_Ship_Waiting;
    ship->hangar        = false;
    ship->git_ok        = true;
    ship->files         = 0;
    ship->task_count    = 1;
    ship->tasks[0]      = (KC_Task){ .text = "its task", .state = EKC_Task_Done };
    Frames(72);                         // The backlog polls once a second of the tests' clock
    TEST_Expect("with Auto off, nothing goes by itself", Backlog()->count == 2 && ship->outbox_state == EKC_Outbox_Empty);
    Click(SPACE.backlog_auto_rect);
    KC_Limit limit = ship->limit_hours;
    long told = ship->limits_at;
    ship->limit_hours = (KC_Limit){ true, 95, (long)time(NULL) + 3600 };
    ship->limits_at   = 1L << 50;
    Frames(72);
    TEST_Expect("the plan without room: it waits", Backlog()->count == 2 && ship->outbox_state == EKC_Outbox_Empty);
    ship->limit_hours.used = 40;
    Frames(72);
    TEST_Expect("with room, the free ship gets the next", Backlog()->count == 1 && strcmp(ship->outbox, "Fix the menu") == 0);
    Frames(72);
    TEST_Expect("one at a time", Backlog()->count == 1);
    ship->limit_hours = limit;
    ship->limits_at   = told;
    KC_SessionOutboxClear(ship);
    ship->state = EKC_Ship_Working;

    // Launch: a new ship with it
    int count = APP.session_count;
    Click(SPACE.backlog_launch_rect[0]);
    TEST_Expect("Launch makes a ship of it", APP.session_count == count + 1 && strcmp(APP.sessions[count].prompt, "Write the docs") == 0
        && WaitFor(BacklogTaken, 1));
    SPACE.orbit_tab = 0;
    SPACE.backlog_repo[0] = '\0';
    Frames(2);
}

static void TestCommander(void)
{
    int count = APP.session_count;
    APP.settings.cockpit_art = false;   // Compact: a commander alone takes both cockpit columns, room for the art
    for (int i = 0; i < GUI_MAX_OPEN_WINS; i++)     // Nothing over the desk
        if (gui_state.window_s[i].id != 0) GUI_MinimizeWindow(gui_state.window_s[i].id);
    KC_DeskDockAll();
    GUI_UnmaximizeWindow(KC_SHIP_WIN_ID(0));
    KC_SpaceOpenCockpit(0);
    SPACE.orbit_tab = 0; Frames(2);
    TEST_Expect("no commander at first", KC_AppCommander() == -1 && SPACE.commander_rect.width > 0);
    Click(SPACE.commander_rect); Frames(2);
    TEST_Expect("one click launches it", APP.session_count == count + 1 && KC_AppCommander() == count && APP.sessions[count].commander);
    KC_Session *commander = &APP.sessions[count];
    TEST_ExpectString("with its name", commander->name, "Commander");
    TEST_ExpectString("and a report first", commander->prompt, KC_COMMANDER_PROMPT);
    TEST_ExpectString("on the selected ship's project", commander->repo, APP.sessions[0].repo);
    TEST_Expect("its Claude Code starts in its cockpit", WaitFor(CommanderUp, 10) && KC_SpaceCockpitShown(count));
    Frames(2);
    TEST_Expect("its title bar is its own color", GUI_GetWindow(KC_SHIP_WIN_ID(count))->colors == KC_LOOK_TITLE_GOLD
        && GUI_GetWindow(KC_SHIP_WIN_ID(0))->colors == KC_LOOK_TITLE_LIGHT);
    TEST_Expect("with the keyboard", GUI_IsFocused(KC_TERMINAL_FOCUS(commander->term)));
    KC_Cockpit *bridge = &SPACE.cockpits[count];
    TEST_Expect("it talks and sends, it runs nothing nor changes code", bridge->talk_rect.width > 0 && bridge->send_rect.width > 0
        && bridge->buttons[EKC_Button_Hangar].width > 0 && bridge->buttons[EKC_Button_Run].width == 0 && bridge->buttons[EKC_Button_Restart].width == 0
        && bridge->buttons[EKC_Button_Stop].width == 0 && bridge->buttons[EKC_Button_Diff].width == 0 && bridge->buttons[EKC_Button_Terminal].width == 0);
    TEST_Expect("it flies first, twice as big", SPACE.lane_of[count] == 0 && SPACE.lane_of[0] == 1 && SPACE.lane_at[0] == 2
        && KC_SpaceShipRect(count).width == 2 * KC_SpaceShipRect(0).width);
    GUI_MinimizeWindow(KC_SHIP_WIN_ID(count)); Frames(2);
    FileItem(1); Frames(2);
    TEST_Expect("File > Talk to commander brings its cockpit back, no other", KC_SpaceCockpitShown(count) && APP.session_count == count + 1);

    char order[100];
    snprintf(order, sizeof(order), "hangar %.8s", APP.sessions[0].id);
    KC_SpaceOpenCockpit(0); KC_SpaceOpenCockpit(count); Frames(2);
    GUI_SetFocus(KC_TERMINAL_FOCUS(commander->term)); Frame();
    Order(commander, order);
    TEST_Expect("its order sends a ship to the hangar", WaitFor(ShipAway, 5) && !KC_SpaceCockpitShown(0));
    TEST_Expect("the user keeps the keyboard", GUI_IsFocused(KC_TERMINAL_FOCUS(commander->term)));
    TEST_Expect("its result is told", strstr(commander->orders_done, "done: hangar ") != NULL);
    Order(commander, "hangar Commander\nburn it\nlaunch Probe");
    TEST_Expect("another brings it back", WaitFor(ShipBack, 5));
    TEST_Expect("never itself, nor what is not an order", !commander->hangar && strstr(commander->orders_done, "that is you") != NULL
        && strstr(commander->orders_done, "FAILED burn") != NULL);

    // An instruction for a ship that is asleep wakes it up, and goes to it
    KC_Session *asleep = &APP.sessions[0];
    KC_SessionOutboxClear(asleep);
    if (asleep->term >= 0) KC_AppFreeTerminal(asleep->term);
    KC_AppListTerminals();
    asleep->term = -1; asleep->state = EKC_Ship_Dormant;
    snprintf(order, sizeof(order), "tell %.8s push it to dev", asleep->id);
    Order(commander, order);
    TEST_Expect("tell: the ship wakes up", WaitFor(ShipTold, 5) && asleep->term >= 0 && APP.terms[asleep->term].running);
    TEST_ExpectString("with its instruction", asleep->outbox, "push it to dev");
    HookEvent(asleep, "{\"hook_event_name\":\"SessionStart\",\"source\":\"resume\"}");
    TEST_Expect("which reaches its Claude Code", ClaudeShows("push it to dev", 3));
    TEST_Expect("the commander stays in front", GUI_IsFocused(KC_TERMINAL_FOCUS(commander->term)) && APP.session == count);

    // The hangar's ships as they got there, the last first, under TODAY,
    // YESTERDAY and OLDER (those of before it was kept)
    int ships = APP.session_count;
    long now = (long)time(NULL);
    long arrived[4] = { now - 100, 0, now - 50, now - 2 * 86400 - 3600 };    // Today, not known, today later, before yesterday
    for (int i = 0; i < 4; i++) {
        KC_Session *away = &APP.sessions[APP.session_count++];
        *away = (KC_Session){ .term = -1, .state = EKC_Ship_Failed, .git = { .pid = -1, .fd = -1 }, .setup = { .pid = -1, .fd = -1 } };
        snprintf(away->name, sizeof(away->name), "Away %d", i);
        away->hangar = true;
    }
    for (int i = 0; i < 4; i++) APP.sessions[ships + i].hangar_at = arrived[i];
    KC_SpaceSetHangar(ships, false);
    KC_SpaceSetHangar(ships, true);
    TEST_Expect("a ship sent to the hangar keeps when", labs(APP.sessions[ships].hangar_at - now) <= 2);
    APP.sessions[ships].hangar_at = now - 100;
    GUI_RaiseWindow(KC_ORBIT_ID);
    SPACE.orbit_tab = 1; Frames(2);
    SPACE.hangar_scroll = 1e6f; Frames(2);         // To the end, now that the list's height is known
    float y[4];
    for (int i = 0; i < 4; i++) y[i] = SPACE.open_rect[ships + i].y;
    TEST_Expect("the hangar by arrival: the last first, those not known last",
        SPACE.open_rect[ships + 1].width > 0 && y[2] < y[0] && y[0] < y[3] && y[3] < y[1]);
    TEST_Expect("today's apart from the older: a row between", y[3] - y[0] >= 2 * KC_ROW_H - 1 && y[0] - y[2] < 2 * KC_ROW_H - 1);
    SPACE.orbit_tab = 0; SPACE.hangar_scroll = 0;

    // The Tasks tab tells what was built last, without the hangar: the
    // project's ships that finished, the last first, and opens them
    for (int i = 0; i < 4; i++) {
        KC_Session *away = &APP.sessions[ships + i];
        snprintf(away->repo, sizeof(away->repo), "%s", i == 3 ? "/elsewhere" : APP.sessions[0].repo);
        snprintf(away->prompt, sizeof(away->prompt), "Built thing %d", i);
        away->parked = i != 1;
    }
    snprintf(SPACE.backlog_repo, sizeof(SPACE.backlog_repo), "%s", APP.sessions[0].repo);
    for (int i = 0; i < KC_MAX_SESSIONS; i++) SPACE.open_rect[i] = (Rectangle){ 0 };
    SPACE.orbit_tab = 3; Frames(2);
    TEST_Expect("the Tasks tab has no Talk to commander", SPACE.commander_rect.width == 0);
    Rectangle *built = &SPACE.open_rect[ships];
    TEST_Expect("the Tasks tab lists the last built, the last first, of this project and finished",
        built[2].width > 0 && built[0].width > 0 && built[2].y < built[0].y && built[1].width == 0 && built[3].width == 0);
    Click(built[0]); Frames(2);
    TEST_Expect("and opens one of them", KC_SpaceCockpitShown(ships));
    KC_SpaceCloseCockpit(ships);
    GUI_RaiseWindow(KC_ORBIT_ID);
    SPACE.orbit_tab = 0; SPACE.backlog_repo[0] = '\0';
    APP.session_count = ships; Frames(2);

    // Full, the orbit takes no more; a ship in the hangar makes room
    int kept = APP.session_count;
    while (KC_AppInOrbit() < KC_MAX_ORBIT) {
        KC_Session *filler = &APP.sessions[APP.session_count++];
        *filler = (KC_Session){ .term = -1, .state = EKC_Ship_Failed, .git = { .pid = -1, .fd = -1 }, .setup = { .pid = -1, .fd = -1 } };
    }
    TEST_Expect("a full orbit launches no other", !KC_AppNewSession(APP.sessions[0].repo, "", "") && APP.status_error);
    KC_SpaceSetHangar(kept, true);
    TEST_Expect("the hangar does not count against it", KC_AppInOrbit() == KC_MAX_ORBIT - 1 && KC_SpaceSetHangar(kept, false));
    APP.sessions[kept].hangar = true;
    APP.sessions[APP.session_count++] = (KC_Session){ .term = -1, .state = EKC_Ship_Failed, .git = { .pid = -1, .fd = -1 }, .setup = { .pid = -1, .fd = -1 } };
    TEST_Expect("none comes back to a full one", !KC_SpaceSetHangar(kept, false) && APP.sessions[kept].hangar);

    // More ships than fit: the hangar's list scrolls, under the buttons
    GUI_Window *orbit   = GUI_GetWindow(KC_ORBIT_ID);
    int last            = APP.session_count - 1;
    APP.sessions[last].hangar = true;
    GUI_RaiseWindow(KC_ORBIT_ID);      // Floating windows were over it
    SPACE.orbit_tab     = 1; Frames(3);
    Rectangle list      = SPACE.hangar_rect, buttons = SPACE.commander_rect;
    Vector2 middle      = { list.x + list.width / 2, list.y + list.height / 2 };
    TEST_Expect("the hangar's list is taller than its place, in the window", SPACE.hangar_height > list.height
        && list.y >= buttons.y + buttons.height && list.y + list.height <= orbit->workspace.y + orbit->workspace.height + 1);
    TEST_Expect("its last ship is out of sight, not drawn", SPACE.open_rect[last].width == 0);
    TEST_Wheel(middle, -1); Frames(2);
    TEST_Expect("the wheel scrolls it", SPACE.hangar_scroll > 0);
    TEST_Wheel(middle, -1000); Frames(2);
    Rectangle open      = SPACE.open_rect[last];
    TEST_Expect("to its last ship, whole", open.width > 0 && open.y >= list.y && open.y + open.height <= list.y + list.height + 1);
    TEST_Expect("the buttons over it stay", SPACE.commander_rect.y == buttons.y && orbit->scroll_offset == 0);
    TEST_Wheel(middle, 1000); Frames(2);
    TEST_Expect("and back to the top", SPACE.hangar_scroll == 0);
    SPACE.orbit_tab     = 0; Frames(2);
    APP.session_count   = kept;
    KC_SpaceOpenCockpit(count); Frames(2);

    KC_SpaceCloseCockpit(count); Frames(2);
    TEST_Expect("put away, the keyboard is free", !KC_SpaceCockpitShown(count) && !GUI_IsFocused(KC_TERMINAL_FOCUS(commander->term)));
    Click(SPACE.commander_rect); Frames(3);
    TEST_Expect("Talk opens its cockpit, no other is launched", APP.session_count == count + 1 && KC_SpaceCockpitShown(count)
        && GUI_IsFocused(KC_TERMINAL_FOCUS(commander->term)));
    HookEvent(commander, "{\"hook_event_name\":\"SessionStart\",\"source\":\"startup\"}");
    TEST_Expect("the commander is ready", WaitFor(CommanderReady, 3));
    KC_SpaceSetScreen(count, 1); KC_SpaceCloseCockpit(count); Frames(2);
    Click(SPACE.commander_rect); Frames(3);
    TEST_Expect("in the conversation, the field has the keyboard", GUI_IsFocused(SPACE.cockpits[count].input));
    // Status and Clean up are in its cockpit, before Hangar
    Rectangle status = KC_SpaceButtonRect(count, EKC_Button_Status), clean = KC_SpaceButtonRect(count, EKC_Button_Clean);
    Rectangle hangar = KC_SpaceButtonRect(count, EKC_Button_Hangar);
    TEST_Expect("its cockpit has Status, Clean up and Hangar, in that order", status.width > 0 && clean.width > 0 && hangar.width > 0
        && status.y == hangar.y && clean.y == hangar.y && status.x < clean.x && clean.x < hangar.x);
    TEST_Expect("and nothing of a ship's", KC_SpaceButtonRect(count, EKC_Button_Run).width == 0 && KC_SpaceButtonRect(count, EKC_Button_Terminal).width == 0);
    Click(status); Frames(2);
    TEST_Expect("Status asks it for a report", KC_SpaceCockpitShown(count) && strcmp(commander->outbox, KC_COMMANDER_PROMPT) == 0);
    Click(KC_SpaceButtonRect(count, EKC_Button_Clean)); Frames(2);
    TEST_ExpectString("one at a time: the first is kept", commander->outbox, KC_COMMANDER_PROMPT);
    HookEvent(commander, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"Fleet report\"}");
    KC_SessionOutboxClear(commander);
    Click(KC_SpaceButtonRect(count, EKC_Button_Clean)); Frames(2);
    TEST_ExpectString("Clean up asks it to hide those done", commander->outbox, KC_COMMANDER_CLEAN);
    TEST_Expect("nothing else was launched", APP.session_count == count + 1);
    KC_SessionOutboxClear(commander);

    // Its context grown, it goes on until the next instruction, which starts
    // another with it; the old one goes to the hangar
    commander->ctx_known = true; commander->ctx_tokens = APP.settings.renew_at * 1000L;
    HookEvent(commander, "{\"hook_event_name\":\"UserPromptSubmit\",\"prompt\":\"and the ship?\"}");
    HookEvent(commander, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"Shall I hide Probe?\"}");
    TEST_Expect("a commander that has answered", WaitFor(CommanderWaits, 3));
    Frames(120);
    KC_SpaceOpenCockpit(count); Frames(2);
    TEST_Expect("by itself, or only opened, it launches no other", APP.session_count == count + 1 && !commander->hangar);
    TEST_Expect("nor with a command of Claude Code's", !KC_AppRelieveCommander(count, "/compact"));
    commander->state = EKC_Ship_Working;
    TEST_Expect("nor while it works", !KC_AppRelieveCommander(count, "yes"));
    commander->state = EKC_Ship_Waiting;
    TEST_Expect("an instruction goes", KC_SpaceSend("yes, hide it"));
    Frames(3);
    KC_Session *fresh = &APP.sessions[count + 1];
    TEST_Expect("to a new commander, the old one in the hangar", APP.session_count == count + 2 && fresh->commander && commander->hangar
        && !fresh->hangar && KC_AppCommander() == count + 1 && commander->outbox_state == EKC_Outbox_Empty);
    TEST_ExpectString("which starts with it", fresh->prompt, "yes, hide it");
    TEST_ExpectString("called the same, numbered", fresh->name, "Commander 2");
    TEST_ExpectString("in the same worktree", fresh->dir, commander->dir);
    TEST_Expect("its cockpit in the old one's place", WaitFor(CommanderUp, 10) && KC_SpaceCockpitShown(count + 1) && !KC_SpaceCockpitShown(count));
    char previous[96], path[KC_PATH_MAX], told[2048] = "";
    snprintf(previous, sizeof(previous), "sessions/%s/previous.md", fresh->id);
    KC_ConfigPath(previous, path, sizeof(path));
    FILE *file = fopen(path, "r");
    if (file != NULL) { told[fread(told, 1, sizeof(told) - 1, file)] = '\0'; fclose(file); }
    TEST_Expect("and it can read what was said", strstr(told, "Shall I hide Probe?") != NULL && strstr(told, "and the ship?") != NULL);
    TEST_Expect("the old one, spoken to again, goes on", (APP.session = count, !KC_AppRelieveCommander(count, "you")));
    APP.session = count + 1;

    // What each ship has used, in its tab
    StatusLine(fresh, "{\"cost\":{\"total_cost_usd\":1.25}}");
    TEST_Expect("its cost is known", WaitFor(CommanderCost, 3));
    SPACE.orbit_tab = 2; Frames(3);
    TEST_Expect("the Stats tab: a row for each ship", SPACE.orbit_rect.width == 0 && SPACE.hangar_height >= KC_ROW_H * (APP.session_count + 3));
    SPACE.orbit_tab = 0; Frames(2);
    KC_SpaceCloseCockpit(count + 1); Frame();

    // new: a ship on its project, with that task; done, it goes to the hangar by itself
    orders_before = APP.session_count;
    Order(fresh, "new Write the docs");
    TEST_Expect("new: a ship is launched", WaitFor(NewShipUp, 10) && APP.session_count == orders_before + 1);
    KC_Session *docs = &APP.sessions[orders_before];
    TEST_Expect("in a worktree of its project", docs->worktree && strcmp(docs->repo, fresh->repo) == 0 && !docs->commander);
    TEST_ExpectString("with its task", docs->prompt, "Write the docs");
    TEST_Expect("its result is told", strstr(fresh->orders_done, "done: new ") != NULL);
    WriteTasks(docs, "# The docs, written\n[x] Docs\n");
    TEST_Expect("named by itself, it takes the name of its title", WaitFor(DocsTitled, 3));
    HookEvent(docs, "{\"hook_event_name\":\"Stop\",\"last_assistant_message\":\"Written and integrated\"}");
    TEST_Expect("done, it goes to the hangar by itself", WaitFor(LastParked, 10));
    // By the title its Claude Code gave its work, not by the instruction as it was said
    TEST_Expect("the notice says which work ended", strstr(APP.status, "Done: The docs, written") != NULL && strstr(APP.status, docs->name) != NULL);
    TEST_Expect("its worktree stays", access(docs->dir, F_OK) == 0);
    KC_SpaceSetHangar(orders_before, false);
    Frames(400);
    TEST_Expect("brought back, it stays", !docs->hangar && docs->parked);
    // A full orbit makes room with the ships that are done, or the order fails
    int filled = APP.session_count;
    while (KC_AppInOrbit() < KC_MAX_ORBIT)
        APP.sessions[APP.session_count++] = (KC_Session){ .term = -1, .state = EKC_Ship_Failed, .git = { .pid = -1, .fd = -1 }, .setup = { .pid = -1, .fd = -1 } };
    Order(fresh, "new Test the docs");
    orders_before = filled;
    TEST_Expect("full: the done ship goes to the hangar for the new one", WaitFor(NewShipUp, 10) && docs->hangar
        && strcmp(APP.sessions[APP.session_count - 1].prompt, "Test the docs") == 0);
    Order(fresh, "new One more");
    Frames(120);
    TEST_Expect("and when none is done, it fails saying why", strstr(fresh->orders_done, "FAILED new One more: the orbit is full") != NULL);
    // As it was for the next tests
    for (int i = APP.session_count - 1; i >= orders_before - 1; i--) {
        if (APP.sessions[i].term >= 0) KC_AppFreeTerminal(APP.sessions[i].term);
        APP.sessions[i].term = -1;
        KC_SessionFree(&APP.sessions[i]);
    }
    APP.session_count = orders_before - 1;
    KC_AppListTerminals();
    KC_AppSaveSessions();
}

// The terminal has the file editor's colors (_terminal.h does not see ImKairos)
static void TestTerminalColors(void)
{
    static const struct { EGUI_Syntax syntax; int ansi; } used[] = {
        { EGUI_Syntax_String, 1 }, { EGUI_Syntax_Comment, 2 }, { EGUI_Syntax_Function, 3 }, { EGUI_Syntax_Keyword, 4 },
        { EGUI_Syntax_Key, 6 }, { EGUI_Syntax_Text, 7 }, { EGUI_Syntax_Number, 10 }, { EGUI_Syntax_Keyword, 12 },
    };
    GUI_ThemeColors editor = GUI_GetThemeColors(EGUI_ThemeColor_KairosEditor);
    for (size_t i = 0; i < sizeof(used) / sizeof(used[0]); i++)
        TEST_Expect(TextFormat("ANSI color %d is the editor's", used[i].ansi),
            ColorIsEqual(KC_TermColor(KC_TERM_PALETTE[used[i].ansi]), GUI_SyntaxColor(used[i].syntax, editor.tx_color_0)));
    TEST_Expect("the terminal's background is the editor's", ColorIsEqual(KC_COLOR_TERM_BG, editor.bg_color_1));
    TEST_Expect("the terminal's text is the editor's", ColorIsEqual(KC_COLOR_TERM_FG, editor.tx_color_0));
}

// The menu bar's Project: the instructions and the checks of the open project
static void TestRules(void)
{
    KC_DeskShowProject(project); Frames(3);
    SPACE.new_prompt[0] = '\0';
    Vector2 menu = { 2 * KC_MENU_BUTTON_W + 48, KC_MENU_H / 2.0f }, item = { 2 * KC_MENU_BUTTON_W + 60, KC_MENU_H + KC_ROW_H * 1.5f };    // The second: the first is Run dev
    for (int i = 0; i < 2; i++) {
        TEST_IN.mouse = i == 0 ? menu : item; Frame();
        TEST_Click(TEST_IN.mouse); Frame();
        TEST_Release(); Frame();
    }
    GUI_Window *window = GUI_GetWindow(KC_RULES_ID);
    TEST_Expect("Project > AGENTS.md opens the instructions", window != NULL && !window->minimized && KC_RULES.tab == EKC_Rules_Agents);
    TEST_Expect("the project has none yet", !KC_RULES.there && KC_RULES.text == NULL && KC_CheckCount(&KC_RULES.check, EKC_CheckGroup_Agents, EKC_Check_Missing) == 1);
    char text[4096];
    int docs = APP.doc_count;
    TEST_IN.mouse = Center(KC_RULES.act); Frame();
    TEST_Click(TEST_IN.mouse); Frame();
    TEST_Release(); Frame();
    ReadFile("AGENTS.md", text, sizeof(text));
    TEST_Expect("Create from Base writes it and opens it in the editor", strstr(text, "## Build and run") != NULL
        && APP.doc_count == docs + 1 && strstr(APP.docs[APP.doc_selected].path, "/project/AGENTS.md") != NULL);
    TEST_Expect("and it is checked", KC_RULES.there && KC_RULES.text != NULL && KC_CheckCount(&KC_RULES.check, EKC_CheckGroup_Agents, EKC_Check_Ok) > 5);

    // For a ship: New ship with the prompt written, nothing launched; a prompt of the user's stays
    int ships = APP.session_count;
    KC_RulesOpen(EKC_Rules_Tests); Frames(2);
    for (int i = 0; i < 2; i++) {
        if (i == 1) snprintf(SPACE.new_prompt, sizeof(SPACE.new_prompt), "mine");
        GUI_RaiseWindow(KC_RULES_ID); GUI_MinimizeWindow(KC_NEW_SHIP_ID); Frame();
        TEST_IN.mouse = Center(KC_RULES.ship); Frame();
        TEST_Click(TEST_IN.mouse); Frame();
        TEST_Release(); Frame();
        window = GUI_GetWindow(KC_NEW_SHIP_ID);
        TEST_Expect("Fix with a ship opens New ship", window != NULL && !window->minimized && APP.session_count == ships);
        if (i == 0) TEST_Expect("with what was found", strstr(SPACE.new_prompt, "- Tests: None found") != NULL && strcmp(SPACE.new_repo, project) == 0);
        else        TEST_ExpectString("a prompt not launched stays", SPACE.new_prompt, "mine");
    }
    SPACE.new_prompt[0] = SPACE.new_name[0] = '\0';
    GUI_MinimizeWindow(KC_NEW_SHIP_ID);

    KC_RulesOpen(EKC_Rules_Commander); Frames(2);
    TEST_Expect("the commander's protocol, without a button to change it", KC_RULES.text != NULL && strstr(KC_RULES.text, "COMMANDER") != NULL
        && KC_RULES.act.width == 0 && KC_RULES.ship.width == 0);
    KC_RULES.scroll = APP.mono.ch * 10.5f;
    TEST_SCISSOR_COUNT = 0; Frame();
    TEST_Expect("scrolled, its text is cut to its area, not drawn over the rows above", KC_RULES.scroll > 0 && CutTo(KC_RULES.area));
    KC_RulesOpen(EKC_Rules_Base); Frames(2);
    TEST_Expect("the base instructions, the IDE's", KC_RULES.text != NULL && !KC_RULES.own && KC_RULES.act.width > 0);
    TEST_IN.mouse = Center(KC_RULES.act); Frame();
    TEST_Click(TEST_IN.mouse); Frame();
    TEST_Release(); Frame();
    TEST_Expect("Edit opens the user's copy", KC_RULES.own && strstr(APP.docs[APP.doc_selected].path, "/kairos-commander/project.md") != NULL);
    GUI_MinimizeWindow(KC_RULES_ID); Frame();
}

int main(void)
{
    snprintf(base, sizeof(base), "/tmp/kc-test-gui-XXXXXX");
    if (mkdtemp(base) == NULL) return 1;
    char config[300];
    snprintf(config, sizeof(config), "%s/config", base);
    snprintf(project, sizeof(project), "%s/project", base);
    mkdir(project, 0755);
    char src[600];
    snprintf(src, sizeof(src), "%s/src", project);
    mkdir(src, 0755);
    WriteFile("src/a.c", "int a;\n");
    setenv("XDG_CONFIG_HOME", config, 1);
    setenv("SHELL", "/bin/sh", 1);
    // Claude Code's stand-in: shows what it is sent
    char fake[400];
    snprintf(fake, sizeof(fake), "%s/fake-claude", base);
    FILE *script = fopen(fake, "w");
    fputs("#!/bin/sh\nexec cat\n", script);
    fclose(script);
    chmod(fake, 0755);
    setenv("KC_CLAUDE", fake, 1);
    if (getcwd(APP.launch_dir, sizeof(APP.launch_dir)) == NULL) return 1;

    KC_AppInit();
    TEST_Expect("Steam Deck mode is off by default", !APP.settings.deck_mode && APP.settings.keyboard_opacity == 0.75f);
    APP.settings.fullscreen = false;    // Only in TestFullscreen
    InitArtWorkingDirectory();
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280, 800, "GUI test: Kairos Commander");
    SetTargetFPS(60);
    gui_state = GUI_MakeStateDefault((Vector2){ 1280, 800 });
    gui_setup = GUI_LoadSetupDefault();
    KC_DeskSetupLook(&gui_setup);
    gui_temp  = GUI_MakeTempDefault();
    GUI_SetContext(&gui_state, &gui_setup, &gui_temp);
    TEST_Expect("monospaced font loads", KC_MonoLoad(&APP.mono, 1));
    KC_SpaceLoad();
    KC_LandLoad(&APP.land, KC_LAND_DIR);
    KC_DeskOpenLauncher(false);
    for (int i = 0; i < EKC_Win_Count; i++) KC_DeskOpenWindow(i);
    KC_DeskSetupLayout();
    KC_DeskDockAll();
    TEST_Expect("project opens", KC_AppOpenProject(project));
    DockIDE();
    Frames(3);

    TestContrast();
    TestWallpaper();
    TestWallpaperOption();
    TestTerminalColors();
    TestHomeTab();
    TestRecentWindow();
    TestExplorerOpensFile();
    TestEditorTyping();
    TestEditorFind();
    TestExternalChange();
    TestTerminal();
    TestCommands();
    TestExplorerPrompts();
    TestDocking();
    TestTray();
    TestShips();
    TestCommander();
    TestBacklog();
    TestKeyboard();
    TestGamepad();
    if (getenv("KC_TEST_NO_MANAGER") == NULL) TestFullscreen();
    TestTalk();
    TestNewShipEnter();
    TestRename();
    TestWakeAfterLimit();
    TestRules();

    KC_AppCloseProject();
    KC_AppCloseAllTerminals();
    for (int i = 0; i < APP.session_count; i++) KC_SessionFree(&APP.sessions[i]);
    KC_SpaceUnload();
    KC_MonoUnload(&APP.mono);
    GUI_UnloadSetup(&gui_setup);
    GUI_UnloadState(&gui_state);
    CloseWindow();
    char command[400];
    snprintf(command, sizeof(command), "rm -r '%s'", base);
    if (system(command) != 0) return 1;
    printf("%s gui tests\n", TEST_FAILURES ? "FAILED" : "passed");
    return TEST_FAILURES ? 1 : 0;
}
