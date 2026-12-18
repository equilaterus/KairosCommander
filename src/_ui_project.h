#pragma once
// > MODULE: UI PROJECT
// The Project window, with three tabs (Home, the welcome; Files, the explorer:
// the tree and the file operations, each confirmed in a prompt row; Git, in
// _ui_diff.h) and the Launcher window (open a directory,
// recent projects, a folder browser).
#include "_ui_terminal.h"

#define KC_BROWSE_MAX   512

// > INDEX
void    KC_ExplorerContents(GUI_Window *window);
void    KC_LauncherContents(GUI_Window *window);

void    KC_GitContents(void);                   // _ui_diff.h
void    KC_SpaceOpenNewShip(const char *repo);  // _ui_space.h
void    KC_DeskShowProject(const char *path);   // _ui_desk.h
void    KC_SpaceOpenImagePath(const char *path); // _ui_space.h
void    KC_LauncherFor(bool project);           // Where the launcher's choice goes
static EGUI_ThemeColor KC_ShipStateTheme(EKC_Ship state);   // _ui_space.h

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// > EXPLORER
// Where New file / New directory create: the selected directory, the
// directory of the selected file, or the root
static void KC_ExplorerTargetDir(char *out)
{
    struct stat info;
    const char *selected = APP.explorer_selected;
    if (selected[0] == '\0' || !KC_PathInside(APP.project, selected) || stat(selected, &info) != 0) {
        snprintf(out, KC_PATH_MAX, "%s", APP.project);
    } else if (S_ISDIR(info.st_mode)) {
        snprintf(out, KC_PATH_MAX, "%s", selected);
    } else {
        const char *slash = strrchr(selected, '/');
        snprintf(out, KC_PATH_MAX, "%.*s", (int)(slash - selected), selected);
    }
}

static void KC_ExplorerOpenPrompt(EKC_Prompt prompt)
{
    if (prompt == EKC_Prompt_Rename || prompt == EKC_Prompt_Delete) {
        if (APP.explorer_selected[0] == '\0' || strcmp(APP.explorer_selected, APP.project) == 0) {
            KC_AppStatus(true, "Select a file or directory first");
            return;
        }
        snprintf(APP.prompt_path, sizeof(APP.prompt_path), "%s", APP.explorer_selected);
    } else {
        KC_ExplorerTargetDir(APP.prompt_path);
    }
    snprintf(APP.prompt_text, sizeof(APP.prompt_text), "%s", prompt == EKC_Prompt_Rename ? KC_Basename(APP.prompt_path) : "");
    APP.prompt          = prompt;
    APP.prompt_focus    = true;
}

static void KC_ExplorerConfirm(void)
{
    char error[160], path[KC_PATH_MAX];
    EKC_Prompt prompt = APP.prompt;
    if (prompt == EKC_Prompt_NewFile || prompt == EKC_Prompt_NewDir) {
        bool is_dir = prompt == EKC_Prompt_NewDir;
        if (!KC_FileCreate(APP.project, APP.prompt_path, APP.prompt_text, is_dir, path, error, sizeof(error))) {
            KC_AppStatus(true, "%s", error);
            return;
        }
        KC_ExplorerReveal(&APP.explorer, path);
        snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s", path);
        if (!is_dir) KC_AppOpenFile(path, 0);
        KC_AppStatus(false, "Created %s", APP.prompt_text);
    } else if (prompt == EKC_Prompt_Rename) {
        if (!KC_FileRename(APP.project, APP.prompt_path, APP.prompt_text, path, error, sizeof(error))) {
            KC_AppStatus(true, "%s", error);
            return;
        }
        // Open documents follow the file, or the directory they are in
        size_t old_length = strlen(APP.prompt_path);
        for (int i = 0; i < APP.doc_count; i++) {
            GUI_Document *doc = &APP.docs[i];
            if (!KC_PathInside(APP.prompt_path, doc->path)) continue;
            char moved[KC_PATH_MAX];
            snprintf(moved, sizeof(moved), "%s%s", path, doc->path + old_length);
            snprintf(doc->path, sizeof(doc->path), "%s", moved);
            doc->lang = GUI_LangForPath(doc->path);
            doc->version++;
        }
        snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s", path);
        KC_AppStatus(false, "Renamed to %s", APP.prompt_text);
    } else if (prompt == EKC_Prompt_Delete) {
        if (!KC_FileDelete(APP.project, APP.prompt_path, error, sizeof(error))) {
            KC_AppStatus(true, "Cannot delete %s: %s", KC_Basename(APP.prompt_path), error);
            APP.prompt = EKC_Prompt_None;
            return;
        }
        KC_AppStatus(false, "Deleted %s", KC_Basename(APP.prompt_path));
        APP.explorer_selected[0] = '\0';
    }
    APP.prompt      = EKC_Prompt_None;
    APP.next_scan   = 0;
}

static void KC_ExplorerPrompt(void)
{
    if (APP.prompt == EKC_Prompt_None || APP.prompt == EKC_Prompt_CloseDoc) return;
    if (APP.prompt == EKC_Prompt_Delete) {
        struct stat info;
        bool is_dir = stat(APP.prompt_path, &info) == 0 && S_ISDIR(info.st_mode);
        GUI_GridForXY(0, KC_ROW_H, 0);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Red)),
            TextFormat("Delete %s%s?", KC_Basename(APP.prompt_path), is_dir ? " (only if empty)" : ""));
        GUI_GridForCols(2, KC_ROW_H);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Delete", NULL)) KC_ExplorerConfirm();
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL)) APP.prompt = EKC_Prompt_None;
        return;
    }
    const char *label = APP.prompt == EKC_Prompt_NewFile ? "New file in " :
                        APP.prompt == EKC_Prompt_NewDir  ? "New directory in " : "Rename ";
    const char *where = APP.prompt == EKC_Prompt_Rename ? KC_Basename(APP.prompt_path) :
                        strcmp(APP.prompt_path, APP.project) == 0 ? "the project" : KC_Basename(APP.prompt_path);
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("%s%s:", label, where));
    if (APP.prompt_focus) {
        GUI_CTX.temp->control_focus_ptr = APP.prompt_text;
        APP.prompt_focus = false;
    }
    GUI_Input(GUI_MakeBox(GUI_GridNextY()), APP.prompt_text, APP.prompt_text, sizeof(APP.prompt_text), EGUI_Input_Text);
    bool focused = GUI_CTX.temp->control_focus_ptr == APP.prompt_text;
    GUI_GridForCols(2, KC_ROW_H);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "OK", NULL) ||
        (focused && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))))
        KC_ExplorerConfirm();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Cancel", NULL) || (focused && IsKeyPressed(KEY_ESCAPE)))
        APP.prompt = EKC_Prompt_None;
}

static void KC_ExplorerTree(Rectangle area)
{
    float cw = APP.mono.cw, rh = APP.mono.ch + 4;
    KC_Explorer *explorer = &APP.explorer;
    Vector2 mouse = GUI_CTX.temp->cursor_current;
    float content = (explorer->count + 1) * rh;
    APP.shape_tree = area;

    // Scroll to the selected row when asked (opening a file reveals it)
    if (APP.explorer_reveal) {
        for (int i = 0; i < explorer->count; i++) {
            if (strcmp(explorer->rows[i].path, APP.explorer_selected) != 0) continue;
            float y = i * rh;
            if (y < APP.explorer_scroll) APP.explorer_scroll = y;
            if (y + rh > APP.explorer_scroll + area.height) APP.explorer_scroll = y + rh - area.height;
        }
        APP.explorer_reveal = false;
    }

    GUI_BASE_CONTROL_ACTIVATED(area, "Tree", APP.project, ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable;
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        APP.explorer_scroll -= GetMouseWheelMove() * rh * 3;
    }
    APP.explorer_scroll = Clamp(APP.explorer_scroll, 0, fmaxf(0, content - area.height));
    int hovered = is_cursor_over ? (int)floorf((mouse.y - area.y + APP.explorer_scroll) / rh) : -1;
    if (hovered >= explorer->count) hovered = -1;
    if (is_active && hovered >= 0) {
        KC_ExplorerRow *row = &explorer->rows[hovered];
        snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s", row->path);
        if (row->is_dir) {
            KC_ExplorerToggle(explorer, row->path);
            KC_ExplorerScan(explorer);
        } else if (KC_IsImageName(row->path, strlen(row->path))) {
            KC_SpaceOpenImagePath(row->path);       // An image: seen, not edited as text
        } else {
            KC_AppOpenFile(row->path, 0);
        }
    }

    GUI_BeginInnerControlScissor(area, 0, 1);
        DrawRectangleRec(area, KC_COLOR_BG);
        int first = (int)(APP.explorer_scroll / rh);
        const char *current = APP.doc_selected >= 0 ? APP.docs[APP.doc_selected].path : "";
        for (int i = first; i < explorer->count && i * rh - APP.explorer_scroll < area.height; i++) {
            KC_ExplorerRow *row = &explorer->rows[i];
            float y = area.y + i * rh - APP.explorer_scroll;
            Rectangle line = { area.x, y, area.width, rh };
            if (strcmp(row->path, APP.explorer_selected) == 0) DrawRectangleRec(line, KC_COLOR_SELECT);
            else if (i == hovered) DrawRectangleRec(line, KC_COLOR_LINE);
            float x = area.x + cw + row->depth * cw * 2;
            Color color = row->is_dir ? KC_COLOR_DIR : KC_COLOR_TEXT;
            if (strcmp(row->path, current) == 0) color = KC_COLOR_CARET;
            if (row->is_dir) KC_MonoGlyph(&APP.mono, row->expanded ? 0x25BE : 0x25B8, x, y + 2, KC_COLOR_DIR);
            int open = KC_AppFindDoc(row->path);
            const char *name = open >= 0 && APP.docs[open].dirty ? TextFormat("%s *", row->name) : row->name;
            KC_MonoText(&APP.mono, name, x + cw * 2, y + 2, area.x + area.width - 4, color);
        }
        if (explorer->truncated)
            KC_MonoText(&APP.mono, "(more files not shown)", area.x + cw, area.y + explorer->count * rh - APP.explorer_scroll,
                area.x + area.width, KC_COLOR_NUMBER);
        DrawRectangleLinesEx(area, 1, KC_COLOR_SCROLL);
    EndScissorMode();
}

// ImKairos #101 paints the title bar's dark band, with the focus or under the
// mouse, also in a window with no title bar: behind its first controls. The
// window's own background again over it, until it is fixed there.
static void KC_DrawPlainTop(const GUI_Window *window)
{
    float border    = GUI_GetFontSetup(GUI_CTX.setup->font)->border * GUI_CTX.state->scale;
    Rectangle in    = AddRect(window->shape, border, border, -border * 2, -border * 2);
    GUI_DrawWindowGradient(in, GUI_GetThemeColors(window->colors).bg_color_1, 0.10f);
    GUI_DrawPattern(in, EGUI_Pattern_Diagonal, SnapFloat(FloatMax(1, GUI_CTX.state->scale)));
}

// The Home tab: the IDE's picture as wide as the window, nothing else (what
// to do without a ship is told in Files and Git)
static void KC_ProjectWelcome(void)
{
    if (!IsTextureValid(APP.splash)) return;
    Rectangle room  = GUI_GridAvailable(GUI_CTX.temp->grid.current_workspace);
    float height    = room.width * APP.splash.height / APP.splash.width;
    GUI_GridForXY(0, fmaxf(KC_ROW_H, fminf(height, room.height)), 0);
    GUI_Image(APP.splash, GUI_GridNextY());
}

void KC_ExplorerContents(GUI_Window *window)
{
    KC_DrawPlainTop(window);
    // Whose files: the ship whose worktree is open, named in the title too
    static char title[96];
    KC_Session *ship = KC_AppSession();
    bool ships = ship != NULL && APP.project_open && strcmp(APP.project, ship->dir) == 0;
    if (ships)                  snprintf(title, sizeof(title), "Project: %s", ship->name);
    else if (APP.project_open)  snprintf(title, sizeof(title), "Project: %s", KC_Basename(APP.project));
    else                        snprintf(title, sizeof(title), "Project");
    window->title = title;
    static const GUI_Tab tabs[EKC_ProjectTab_Count] = { { .label = "Home" }, { .label = "Files" }, { .label = "Git" } };
    static GUI_Tabs strip = { .selected = &APP.project_tab, .count = EKC_ProjectTab_Count, .tabs = tabs };
    GUI_GridForXY(0, GUI_TabStripHeight(GUI_GetFont()), 0);
    APP.shape_project_tabs = GUI_GridNextY();
    GUI_TabStrip(GUI_MakeBox(APP.shape_project_tabs), &strip);
    APP.shape_no_ship = (Rectangle){ 0 };
    if (APP.project_tab == EKC_ProjectTab_Home) {
        KC_ProjectWelcome();
        return;
    }
    if (!APP.project_open) {
        GUI_GridForXY(0, KC_ROW_H, 0);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), APP.session_count > 0 ? "No ship selected." : "No ships yet.");
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), APP.session_count > 0 ? "Click a ship in the Orbit: its worktree shows here." : "Launch one: its worktree shows here.");
        APP.shape_no_ship = GUI_GridNextY();
        if (GUI_Button(GUI_MakeBoxColor(APP.shape_no_ship, EGUI_ThemeColor_Green), "New ship...", NULL))
            KC_SpaceOpenNewShip(NULL);
        return;
    }
    if (APP.project_tab == EKC_ProjectTab_Git) {
        KC_GitContents();
        return;
    }
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), KC_TextTheme(GUI_GetThemeColor(), ships ? KC_ShipStateTheme(ship->state) : EGUI_ThemeColor_Gray)),
        ships ? TextFormat("%s  -  branch %s", ship->name, ship->branch[0] ? ship->branch : "(not a repository)") : TextFormat("Project %s", APP.project));
    GUI_GridForCols(4, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "+File", NULL)) KC_ExplorerOpenPrompt(EKC_Prompt_NewFile);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "+Dir", NULL)) KC_ExplorerOpenPrompt(EKC_Prompt_NewDir);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Rename", NULL)) KC_ExplorerOpenPrompt(EKC_Prompt_Rename);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Delete", NULL)) KC_ExplorerOpenPrompt(EKC_Prompt_Delete);
    KC_ExplorerPrompt();
    GUI_GridForXY(0, -60, 0);
    KC_ExplorerTree(GUI_GridNextY());
}
// < EXPLORER

// > LAUNCHER
static char KC_BrowseNames[KC_BROWSE_MAX][KC_NAME_MAX];
static int  KC_BrowseCount = -1;
static char KC_BrowseLoaded[KC_PATH_MAX];

static int KC_NameCompare(const void *a, const void *b)
{
    return strcasecmp((const char *)a, (const char *)b);
}

// The directories in APP.browse_dir, read again when it changes
static void KC_BrowseLoad(void)
{
    if (KC_BrowseCount >= 0 && strcmp(KC_BrowseLoaded, APP.browse_dir) == 0) return;
    snprintf(KC_BrowseLoaded, sizeof(KC_BrowseLoaded), "%s", APP.browse_dir);
    KC_BrowseCount = 0;
    DIR *handle = opendir(APP.browse_dir);
    struct dirent *entry;
    while (handle != NULL && (entry = readdir(handle)) != NULL && KC_BrowseCount < KC_BROWSE_MAX) {
        char path[KC_PATH_MAX];
        struct stat info;
        if (entry->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", APP.browse_dir, entry->d_name);
        if (stat(path, &info) != 0 || !S_ISDIR(info.st_mode)) continue;
        snprintf(KC_BrowseNames[KC_BrowseCount++], KC_NAME_MAX, "%s", entry->d_name);
    }
    if (handle != NULL) closedir(handle);
    qsort(KC_BrowseNames, (size_t)KC_BrowseCount, KC_NAME_MAX, KC_NameCompare);
}

// The chosen directory goes to the New ship window, or (File > Change
// project) opens in the Project window
static bool KC_LauncherProject;

void KC_LauncherFor(bool project)
{
    KC_LauncherProject = project;
}

static void KC_LauncherOpen(const char *path)
{
    GUI_MinimizeWindow(KC_LAUNCHER_ID);
    if (KC_LauncherProject) KC_DeskShowProject(path);
    else                    KC_SpaceOpenNewShip(path);
    KC_LauncherProject = false;
}

void KC_LauncherContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    window->title = KC_LauncherProject ? "Change project" : "Choose a project for a new ship";
    if (APP.browse_dir[0] == '\0') snprintf(APP.browse_dir, sizeof(APP.browse_dir), "%s", APP.launch_dir);

    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "The project of the new ship: a directory, nothing is written into it.");
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Input(GUI_MakeBox(GUI_GridNextXn(5)), APP.launcher_path, APP.launcher_path, sizeof(APP.launcher_path), EGUI_Input_Text);
    bool typed_enter = GUI_CTX.temp->control_focus_ptr == APP.launcher_path && IsKeyPressed(KEY_ENTER);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Choose", NULL) || typed_enter)
        KC_LauncherOpen(APP.launcher_path);
    if (APP.history.last[0] != '\0') {
        GUI_GridForXY(0, KC_ROW_H, 0);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextY(), EGUI_ThemeColor_Green),
                TextFormat("Last: %s", KC_Basename(APP.history.last)), NULL))
            KC_LauncherOpen(APP.history.last);
    }

    // Recent projects
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Abstractica)), "Recent projects");
    if (APP.history.count == 0) {
        GUI_GridForXY(0, KC_ROW_H, 0);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "(none yet)");
    }
    for (int i = 0; i < APP.history.count; i++) {
        const char *path = APP.history.items[i].path;
        GUI_GridForCols(8, KC_ROW_H);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextXn(2)), KC_Basename(path), NULL)) {
            KC_LauncherOpen(path);
            return;
        }
        GUI_Text(GUI_MakeBox(GUI_GridNextXn(5)), path);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Remove", NULL)) {
            KC_HistoryRemove(&APP.history, i);
            KC_HistorySave(&APP.history);
            return;
        }
    }

    // Folder browser
    KC_BrowseLoad();
    GUI_GridForXY(0, KC_ROW_H, 0);
    GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), KC_TextTheme(GUI_GetThemeColor(), EGUI_ThemeColor_Abstractica)), TextFormat("Browse: %s", APP.browse_dir));
    GUI_GridForCols(3, KC_ROW_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Up", NULL)) {
        char *slash = strrchr(APP.browse_dir, '/');
        if (slash != NULL && slash != APP.browse_dir) *slash = '\0';
        else snprintf(APP.browse_dir, sizeof(APP.browse_dir), "/");
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Home", NULL) && getenv("HOME") != NULL)
        snprintf(APP.browse_dir, sizeof(APP.browse_dir), "%s", getenv("HOME"));
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Open this one", NULL)) {
        KC_LauncherOpen(APP.browse_dir);
        return;
    }
    for (int i = 0; i < KC_BrowseCount; i += 3) {
        GUI_GridForCols(3, KC_ROW_H);
        for (int j = i; j < i + 3 && j < KC_BrowseCount; j++) {
            if (!GUI_Button(GUI_MakeBox(GUI_GridNextX()), KC_BrowseNames[j], NULL)) continue;
            char next[KC_PATH_MAX];
            snprintf(next, sizeof(next), "%s/%s", strcmp(APP.browse_dir, "/") == 0 ? "" : APP.browse_dir, KC_BrowseNames[j]);
            snprintf(APP.browse_dir, sizeof(APP.browse_dir), "%s", next);
            snprintf(APP.launcher_path, sizeof(APP.launcher_path), "%s", next);
            return;
        }
    }
}
// < LAUNCHER
#endif
// < MODULE: UI PROJECT
