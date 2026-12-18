#pragma once
// > MODULE: UI CHECK
// The Instructions window (the menu bar's Project): what agents are told, and
// whether the project is ready for them. Its tabs:
//
//   AGENTS.md   the project's own instructions, with what they lack (_check.h)
//   Structure   its folders, its unity build, its scripts
//   Tests       simple, one command, without windows, sound nor waits
//   Base        what a ship is told where there is no AGENTS.md; the user's to edit
//   Commander   a commander's protocol, as it comes with the IDE: only read
//
// The project is the one of the Project window: a ship's worktree, or one
// opened from the menu. Nothing is changed by itself: Create and Edit are the
// user's, and a ship to fix it goes through New ship, with its prompt written.
#include "_ui_space.h"

typedef enum {
    EKC_Rules_Agents,       // The first ones as EKC_CheckGroup
    EKC_Rules_Structure,
    EKC_Rules_Tests,
    EKC_Rules_Base,
    EKC_Rules_Commander,
    EKC_Rules_Count
} EKC_Rules;

// > INDEX
void    KC_RulesOpen(EKC_Rules tab);
void    KC_RulesContents(GUI_Window *window);
void    KC_RulesPrompt(EKC_CheckGroup group, char *out, size_t size);   // For the ship that fixes it

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

#define KC_RULES_POLL_S     1.0

static struct {
    int         tab;                    // EKC_Rules
    char        dir[KC_PATH_MAX];       // Of the project checked
    KC_Check    check;
    char        path[KC_PATH_MAX];      // Of the text shown, empty without it
    char        *text;
    bool        there;                  // The project has its AGENTS.md (or CLAUDE.md)
    bool        own;                    // The base is the user's copy
    int64_t     mtime;
    double      next;
    float       scroll;
    bool        dragging;
    char        filled[2048];           // The prompt left in New ship
    Rectangle   area, act, ship;        // Where the text and its buttons were drawn
} KC_RULES;

static bool KC_RulesOfProject(void)
{
    return KC_RULES.tab <= EKC_Rules_Tests;
}

static int64_t KC_RulesTime(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 ? (int64_t)info.st_mtim.tv_sec * 1000 + info.st_mtim.tv_nsec / 1000000 : 0;
}

// The tab's text, and the project checked again
static void KC_RulesRead(void)
{
    free(KC_RULES.text);
    KC_RULES.text       = NULL;
    KC_RULES.path[0]    = '\0';
    snprintf(KC_RULES.dir, sizeof(KC_RULES.dir), "%s", APP.project_open ? APP.project : "");
    if (KC_RulesOfProject()) {
        KC_RULES.check.count = 0;
        KC_RULES.there = false;
        if (!APP.project_open) return;
        KC_CheckRun(APP.project, &KC_RULES.check);
        char path[KC_PATH_MAX];
        KC_RULES.there = KC_AgentsPath(APP.project, path, sizeof(path));
        if (KC_RULES.tab == EKC_Rules_Agents) snprintf(KC_RULES.path, sizeof(KC_RULES.path), "%s", path);
    } else if (KC_RULES.tab == EKC_Rules_Base) {
        KC_BasePath(KC_RULES.path, sizeof(KC_RULES.path), &KC_RULES.own);
    } else {
        snprintf(KC_RULES.path, sizeof(KC_RULES.path), "%s", KC_COMMANDER_FILE);
    }
    if (KC_RULES.path[0] != '\0') KC_RULES.text = KC_ReadText(KC_RULES.path, KC_CHECK_FILE_MAX);
    KC_RULES.mtime = KC_RulesTime(KC_RULES.path);
}

static void KC_RulesSelect(int tab)
{
    KC_RULES.tab    = tab;
    KC_RULES.scroll = 0;
    KC_RulesRead();
}

// Another project in the window, or the file changed (a ship or the editor writes it)
static void KC_RulesPoll(void)
{
    if (strcmp(KC_RULES.dir, APP.project_open ? APP.project : "") != 0) { KC_RulesSelect(KC_RULES.tab); return; }
    if (GetTime() < KC_RULES.next) return;
    KC_RULES.next = GetTime() + KC_RULES_POLL_S;
    char path[KC_PATH_MAX];
    if (KC_RULES.tab == EKC_Rules_Agents && APP.project_open) {
        KC_AgentsPath(APP.project, path, sizeof(path));
        if (strcmp(path, KC_RULES.path) != 0) { KC_RulesRead(); return; }
    }
    if (KC_RULES.path[0] != '\0' && KC_RulesTime(KC_RULES.path) != KC_RULES.mtime) KC_RulesRead();
}

void KC_RulesPrompt(EKC_CheckGroup group, char *out, size_t size)
{
    static const char *tasks[EKC_CheckGroup_Count] = {
        "Review this project's AGENTS.md (create it if there is none) so that an agent can work here with nothing else: how to build, "
        "run and test, where things go, branches, commits and what is forbidden. Check every line against the repository: keep what is true, "
        "correct what is not, add what is missing. Short, the details in docs/. ",
        "Bring this project's structure to the one of our C projects: src/main.c as the one translation unit, modules as headers with their "
        "implementation under IMPLEMENT_ALL, scripts in run/, tests in tst/, documents in docs/, libraries pinned in lib/, what is built in bin/. "
        "Move files with git mv and without changing behavior. ",
        "Review this project's tests: one command (run/test-linux.sh), small C programs without a framework, fast, with no fixed waits, "
        "that never open a window on the desktop, take the focus, make sound nor open other programs (headless gamescope or xvfb-run when "
        "one needs a window). Run them and say how long they take. ",
    };
    char base[KC_PATH_MAX], found[1024];
    KC_CheckFindings(&KC_RULES.check, group, found, sizeof(found));
    int at = snprintf(out, size, "%s", tasks[group]);
    if (KC_BasePath(base, sizeof(base), NULL) && at >= 0 && (size_t)at < size) {
        char full[KC_PATH_MAX];
        at += snprintf(out + at, size - (size_t)at, "How we work, to compare: %s\n", realpath(base, full) != NULL ? full : base);
    }
    if (found[0] != '\0' && at >= 0 && (size_t)at < size)
        snprintf(out + at, size - (size_t)at, "\nAn automatic check found this, by words and names, so judge each one:\n%s", found);
}

// New ship with the prompt written: the user reads it and launches it
static void KC_RulesShip(void)
{
    const KC_Session *session   = KC_AppSession();
    EKC_CheckGroup group        = (EKC_CheckGroup)KC_RULES.tab;
    static const char *names[EKC_CheckGroup_Count] = { "Review AGENTS.md", "Project structure", "Review tests" };
    if (SPACE.new_prompt[0] != '\0' && strcmp(SPACE.new_prompt, KC_RULES.filled) != 0) {
        KC_AppStatus(true, "New ship has a prompt of yours not launched yet");
        KC_SpaceOpenNewShip(NULL);
        return;
    }
    KC_RulesPrompt(group, SPACE.new_prompt, sizeof(SPACE.new_prompt));
    snprintf(KC_RULES.filled, sizeof(KC_RULES.filled), "%s", SPACE.new_prompt);
    snprintf(SPACE.new_name, sizeof(SPACE.new_name), "%s", names[group]);
    KC_SpaceOpenNewShip(session != NULL && strcmp(session->dir, APP.project) == 0 ? session->repo : APP.project);
}

// Edit, or Create when the project has none
static void KC_RulesEdit(void)
{
    char path[KC_PATH_MAX];
    if (KC_RULES.tab == EKC_Rules_Base) {
        if (!KC_BaseOwn(path, sizeof(path))) { KC_AppStatus(true, "Cannot write your copy of the base instructions"); return; }
    } else {
        if (!KC_RULES.there && !KC_AgentsCreate(APP.project)) { KC_AppStatus(true, "Cannot create AGENTS.md"); return; }
        KC_AgentsPath(APP.project, path, sizeof(path));
    }
    KC_RulesRead();
    if (KC_AppOpenFile(path, 0)) GUI_RaiseWindow(KC_WIN_ID(EKC_Win_Editor));
}

// > TEXT
// Text wrapped by words from `x` to `right`, its next rows from `indent`;
// returns the y after it. Only what is in sight is drawn
static float KC_RulesWrap(const char *text, int length, float x, float indent, float right, float y, Rectangle area, Color tint)
{
    float at = x;
    for (int i = 0; i < length;) {
        int word = i;
        float width = 0;
        while (word < length && text[word] == ' ') { width += APP.mono.cw; word++; }
        int letters = word;
        while (word < length && text[word] != ' ') { int size = 0; width += APP.mono.cw * KC_MonoWidth(GetCodepointNext(text + word, &size)); word += size; }
        if (at > x && at + width > right) { at = indent; y += APP.mono.ch; i = letters; }
        while (i < word && i < length) {
            int size = 0, codepoint = GetCodepointNext(text + i, &size);
            float cells = APP.mono.cw * (codepoint == '\t' ? 4 : KC_MonoWidth(codepoint));
            if (at + cells > right && at > indent) { at = indent; y += APP.mono.ch; }     // A word longer than a row
            if (y + APP.mono.ch >= area.y && y <= area.y + area.height) KC_MonoGlyph(&APP.mono, codepoint, at, y, tint);
            at += cells;
            i += size;
        }
    }
    return y + APP.mono.ch;
}

// What was checked, then the file; returns its whole height
static float KC_RulesText(Rectangle area, float right)
{
    static const char *marks[] = { "OK", "LOOK", "MISSING", "-" };
    static const Color tints[] = { { 120, 200, 110, 255 }, { 230, 190, 90, 255 }, { 230, 100, 90, 255 }, { 110, 112, 118, 255 } };
    float cw = APP.mono.cw, ch = APP.mono.ch, x = area.x + cw, top = area.y + 6 - KC_RULES.scroll, y = top;
    if (KC_RulesOfProject() && !APP.project_open)
        return KC_RulesWrap("No project open: click a ship, or File > Change project.", 56, x, x, right, y, area, KC_COLOR_NUMBER) - top;
    // What is wrong first
    static const EKC_Check order[] = { EKC_Check_Missing, EKC_Check_Look, EKC_Check_None, EKC_Check_Ok };
    for (int pass = 0; KC_RulesOfProject() && pass < 4; pass++) {
        for (int i = 0; i < KC_RULES.check.count; i++) {
            const KC_CheckItem *item = &KC_RULES.check.items[i];
            if ((int)item->group != KC_RULES.tab || item->state != order[pass]) continue;
            KC_RulesWrap(marks[item->state], (int)strlen(marks[item->state]), x, x, right, y, area, tints[item->state]);
            const char *line = TextFormat("%s: %s", item->title, item->detail);
            y = KC_RulesWrap(line, (int)strlen(line), x + cw * 9, x + cw * 9, right, y, area, item->state == EKC_Check_Ok ? KC_COLOR_NUMBER : KC_COLOR_TEXT) + 2;
        }
    }
    if (KC_RulesOfProject()) y += ch;
    if (KC_RULES.path[0] != '\0' && KC_RULES.text == NULL)
        y = KC_RULES.tab == EKC_Rules_Agents ? y : KC_RulesWrap("It cannot be read.", 18, x, x, right, y, area, KC_COLOR_NUMBER);
    if (KC_RULES.text != NULL && KC_RulesOfProject()) {
        DrawRectangleRec((Rectangle){ area.x, y - ch / 2, right - area.x, 1 }, KC_COLOR_SCROLL);
        y += ch / 2;
    }
    bool code = false;
    for (const char *line = KC_RULES.text; line != NULL && *line != '\0';) {
        int length = (int)strcspn(line, "\r\n"), spaces = (int)strspn(line, " ");
        bool fence = strncmp(line + spaces, "```", 3) == 0;
        if (fence) code = !code;
        bool bullet = spaces < length && strchr("-*", line[spaces]) != NULL && line[spaces + 1] == ' ';
        Color tint = fence ? KC_COLOR_NUMBER : code ? KC_COLOR_CARET : line[0] == '#' ? KC_COLOR_DIR : KC_COLOR_TEXT;
        float indent = x + cw * (float)(spaces + (bullet ? 2 : 0));
        y = length == 0 ? y + ch : KC_RulesWrap(line, length, x, indent, right, y, area, tint);
        line += length;
        if (*line == '\r') line++;
        if (*line == '\n') line++;
    }
    return y - top + 8;
}

static void KC_RulesArea(Rectangle area)
{
    static float content;       // Of the last frame: the text tells it as it is drawn
    KC_RULES.area = area;
    float limit = fmaxf(0, content - area.height);
    GUI_BASE_CONTROL_FOCUSED(&KC_RULES, area, "Instructions", "", ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable;
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        KC_RULES.scroll -= GetMouseWheelMove() * APP.mono.ch * 3;
    }
    if (is_focused) {
        if (KC_KeyRepeat(KEY_DOWN))         KC_RULES.scroll += APP.mono.ch;
        if (KC_KeyRepeat(KEY_UP))           KC_RULES.scroll -= APP.mono.ch;
        if (KC_KeyRepeat(KEY_PAGE_DOWN))    KC_RULES.scroll += area.height - APP.mono.ch * 2;
        if (KC_KeyRepeat(KEY_PAGE_UP))      KC_RULES.scroll -= area.height - APP.mono.ch * 2;
        if (IsKeyPressed(KEY_HOME))         KC_RULES.scroll = 0;
        if (IsKeyPressed(KEY_END))          KC_RULES.scroll = limit;
    }
    Vector2 mouse = GUI_CTX.temp->cursor_current;
    if (just_focused && mouse.x >= area.x + area.width - KC_SCROLLBAR_W) KC_RULES.dragging = true;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) KC_RULES.dragging = false;
    if (KC_RULES.dragging) KC_RULES.scroll = (mouse.y - area.y) / area.height * content - area.height / 2;
    KC_RULES.scroll = Clamp(KC_RULES.scroll, 0, limit);
    GUI_BeginInnerControlScissor(area, 0, 1);    // The text scrolled away stays inside, not over the rows above
        DrawRectangleRec(area, KC_COLOR_TERM_BG);
        content = KC_RulesText(area, area.x + area.width - KC_SCROLLBAR_W - APP.mono.cw);
        KC_DrawScrollbar((Rectangle){ area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height }, KC_RULES.scroll, content, area.height, true);
    EndScissorMode();
}
// < TEXT

void KC_RulesContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    KC_RulesPoll();
    static const GUI_Tab tabs[EKC_Rules_Count] = { { .label = "AGENTS.md" }, { .label = "Structure" }, { .label = "Tests" }, { .label = "Base" }, { .label = "Commander" } };
    static int selected;
    static GUI_Tabs strip = { .selected = &selected, .count = EKC_Rules_Count, .tabs = tabs };
    selected = KC_RULES.tab;
    GUI_GridForXY(0, GUI_TabStripHeight(GUI_GetFont()), 0);
    GUI_TabStrip(GUI_MakeBox(GUI_GridNextY()), &strip);
    if (selected != KC_RULES.tab) KC_RulesSelect(selected);

    EKC_CheckGroup group = (EKC_CheckGroup)KC_RULES.tab;
    GUI_GridForXY(0, KC_ROW_H, 0);
    if (KC_RULES.tab == EKC_Rules_Commander) {
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "What every commander is told when it starts. It comes with the IDE: only read here.");
    } else if (KC_RULES.tab == EKC_Rules_Base) {
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "What a ship is told in a project without AGENTS.md, and what a new AGENTS.md starts from.");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), KC_RULES.own ? TextFormat("Yours: %s", KC_RULES.path) : "The ones that come with the IDE. Edit makes your own copy.");
    } else if (APP.project_open) {
        int missing = KC_CheckCount(&KC_RULES.check, group, EKC_Check_Missing), look = KC_CheckCount(&KC_RULES.check, group, EKC_Check_Look);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), APP.project);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), KC_TextTheme(GUI_GetThemeColor(), missing > 0 ? EGUI_ThemeColor_Red : look > 0 ? EGUI_ThemeColor_Orange : EGUI_ThemeColor_Green)),
            TextFormat("%d OK, %d missing, %d to look at", KC_CheckCount(&KC_RULES.check, group, EKC_Check_Ok), missing, look));
    }
    KC_RULES.act = KC_RULES.ship = (Rectangle){ 0 };
    bool project = KC_RulesOfProject() && APP.project_open;
    if (project || KC_RULES.tab == EKC_Rules_Base) {
        GUI_GridForCols(4, KC_ROW_H);
        if (project && GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Check again", NULL)) KC_RulesRead();
        if (KC_RULES.tab == EKC_Rules_Agents || KC_RULES.tab == EKC_Rules_Base) {
            KC_RULES.act = GUI_GridNextX();
            if (GUI_Button(GUI_MakeBox(KC_RULES.act), project && !KC_RULES.there ? "Create from Base" : "Edit", NULL)) KC_RulesEdit();
        }
        if (project) {
            KC_RULES.ship = GUI_GridNextX();
            if (GUI_Button(GUI_MakeBoxColor(KC_RULES.ship, EGUI_ThemeColor_Green), KC_RULES.tab == EKC_Rules_Agents ? "Review with a ship" : "Fix with a ship", NULL)) KC_RulesShip();
        }
    }
    GUI_GridForXY(0, -60, 0);
    KC_RulesArea(GUI_GridNextY());
}

void KC_RulesOpen(EKC_Rules tab)
{
    KC_RulesSelect(tab);
    if (GUI_GetWindow(KC_RULES_ID) == NULL) {
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_RULES_ID, KC_RulesContents);
        opt.title           = "Instructions";
        opt.colors          = KC_LOOK_TITLE_DARK;
        float width = fminf(900, GetScreenWidth() - 40.0f), height = fminf(700, GetScreenHeight() - 80.0f);
        opt.shape           = (Rectangle){ (GetScreenWidth() - width) / 2, (GetScreenHeight() - height) / 2, width, height };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_RULES_ID);
    GUI_RaiseWindow(KC_RULES_ID);
}
#endif
// < MODULE: UI CHECK
