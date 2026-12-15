// The real IDE, frame by frame, with scripted mouse and keyboard (ImKairos's
// tests/input.h: raylib's input functions are wrapped at link time). A real
// shell runs in the terminal and real files are edited, in /tmp.
#define IDE_SYNTAX_HL 0
#define IMPLEMENT_ALL 1
#define STB_TRUETYPE_IMPLEMENTATION
#include "3rd/stb_truetype.h"
#include "global.h"
#include "gui.h"
#include "tests/input.h"

#include "_script.h"

// Input functions the IDE uses beyond the ones tests/input.h wraps
bool __wrap_IsKeyPressedRepeat(int key)         { (void)key; return false; }
bool __wrap_IsMouseButtonReleased(int button)   { (void)button; return false; }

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
    KC_Document *doc = &APP.docs[0];
    TEST_Click((Vector2){ APP.shape_text.x + 4, APP.shape_text.y + 4 });
    Frame();
    TEST_Expect("editor has the focus", GUI_CTX.temp->control_focus_ptr == KC_EDITOR_FOCUS);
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
    TEST_Expect("terminal has the focus", GUI_CTX.temp->control_focus_ptr == KC_TERMINAL_FOCUS);
    TEST_Type("echo kc-$((6*7)); pwd");
    TEST_Key(KEY_ENTER);
    Frame();
    TEST_Expect("typed command runs", WaitTerminal("kc-42", 5));
    TEST_Expect("in the project directory", WaitTerminal(project, 1));
    // Ctrl+C interrupts the running command, the shell stays
    TEST_Type("sleep 30");
    TEST_Key(KEY_ENTER);
    Frame();
    FramesFor(0.3);
    Press(KEY_LEFT_CONTROL, KEY_C);
    FramesFor(0.1);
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

static void TestDocking(void)
{
    GUI_Window *editor = GUI_GetWindow(KC_WIN_ID(EKC_Win_Editor));
    Rectangle title = GUI_GetWindowTitle(editor->shape);
    Vector2 start = { title.x + 60, title.y + title.height / 2 };
    TEST_Click(start); Frame();
    TEST_Drag((Vector2){ start.x + 4, start.y + 4 }); Frame();
    TEST_Expect("a small drag keeps it docked", APP.workspace.windows[EKC_Win_Editor].docked);
    for (int i = 1; i <= 5; i++) { TEST_Drag((Vector2){ start.x + 30 * i, start.y + 20 * i }); Frame(); }
    TEST_Expect("dragging the title undocks it", !APP.workspace.windows[EKC_Win_Editor].docked);
    TEST_Expect("it follows the mouse", editor->shape.y > title.y + 40);
    Vector2 drop = Center(KC_DeskDropBox(EKC_Win_Editor));
    TEST_Drag(drop); Frame();
    TEST_Release(); Frame(); Frame();
    TEST_Expect("dropping it on its box docks it", APP.workspace.windows[EKC_Win_Editor].docked);

    // The gap right of the explorer moves the split
    float before = APP.workspace.explorer_width;
    GUI_Window *explorer = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
    Vector2 gap = { explorer->shape.x + explorer->shape.width + KC_GAP / 2.0f, explorer->shape.y + 200 };
    TEST_Click(gap); Frame();
    TEST_Drag((Vector2){ gap.x + 150, gap.y }); Frame(); Frame();
    TEST_Release(); Frame();
    TEST_Expect("dragging the splitter widens the explorer", APP.workspace.explorer_width > before + 0.05f);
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
    if (getcwd(APP.launch_dir, sizeof(APP.launch_dir)) == NULL) return 1;

    KC_AppInit();
    InitArtWorkingDirectory();
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280, 800, "GUI test: Kairos Commander");
    SetTargetFPS(60);
    gui_state = GUI_MakeStateDefault((Vector2){ 1280, 800 });
    gui_setup = GUI_LoadSetupDefault();
    gui_temp  = GUI_MakeTempDefault();
    GUI_SetContext(&gui_state, &gui_setup, &gui_temp);
    TEST_Expect("monospaced font loads", KC_MonoLoad(&APP.mono, 1));
    KC_DeskOpenLauncher(false);
    for (int i = 0; i < EKC_Win_Count; i++) KC_DeskOpenWindow(i);
    TEST_Expect("project opens", KC_AppOpenProject(project));
    Frames(3);

    TestExplorerOpensFile();
    TestEditorTyping();
    TestExternalChange();
    TestTerminal();
    TestCommands();
    TestDocking();
    TestExplorerPrompts();

    KC_AppCloseProject();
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
