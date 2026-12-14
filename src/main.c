#define _XOPEN_SOURCE 700
#include "kc.h"
#include "terminal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define IDE_SYNTAX_HL 0
#define IMPLEMENT_ALL 1
#define STB_TRUETYPE_IMPLEMENTATION
#include "3rd/stb_truetype.h"
#include "global.h"
#include "gui.h"

#define KC_EXPLORER_WINDOW 1
#define KC_EDITOR_WINDOW   2
#define KC_TERMINAL_WINDOW 3
#define KC_LAUNCHER_WINDOW 4
#define KC_TOP_H           38.0f
#define KC_BOTTOM_H        34.0f
#define KC_TERMINALS       4
#define KC_EXPANDED        128
#define KC_SPLASH_SECONDS  2.0
#define KC_SPLASH_FADE     0.35

typedef struct KC_WindowRuntime {
    int id;
    Rectangle last_shape;
    bool moving;
    bool drag_was_docked;
    char drag_slot[KC_SLOT_NAME_MAX];
    KC_Rect drag_rect;
} KC_WindowRuntime;

typedef struct KC_App {
    char launch_directory[KC_PATH_MAX];
    char project[KC_PATH_MAX];
    char project_input[KC_PATH_MAX];
    bool project_open;
    KC_History history;
    KC_Workspace workspace;
    KC_Explorer explorer;
    KC_Commands commands;
    KC_Document documents[KC_MAX_DOCUMENTS];
    int document_count;
    int selected_document;
    char search[256];
    bool highlight;
    bool close_armed;
    char expanded[KC_EXPANDED][KC_PATH_MAX];
    int expanded_count;
    char selected_path[KC_PATH_MAX];
    char file_path[KC_PATH_MAX];
    char rename_path[KC_PATH_MAX];
    int file_action;
    KC_Terminal terminals[KC_TERMINALS];
    int selected_terminal;
    char terminal_input[2048];
    bool raw_terminal;
    KC_WindowRuntime window_runtime[3];
    bool exit_armed;
    char status[512];
    double next_file_poll;
    double next_workspace_save;
    bool exit_requested;
} KC_App;

static KC_App APP;
static GUI_State GUI_STATE;
static GUI_Setup GUI_SETUP;
static GUI_Temp GUI_TEMP;

static void ExplorerContents(GUI_Window *window);
static void EditorContents(GUI_Window *window);
static void TerminalContents(GUI_Window *window);
static void LauncherContents(GUI_Window *window);

static void AppStatus(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(APP.status, sizeof(APP.status), format, arguments);
    va_end(arguments);
}

static bool AppHasDirtyDocuments(void)
{
    for (int i = 0; i < APP.document_count; i++)
        if (APP.documents[i].dirty) return true;
    return false;
}

static Rectangle AppWindowLimits(void)
{
    return (Rectangle){ 0, KC_TOP_H, (float)GetScreenWidth(),
        (float)GetScreenHeight() - KC_TOP_H - KC_BOTTOM_H };
}

static KC_Rect AppToRect(Rectangle rectangle)
{
    return (KC_Rect){ rectangle.x, rectangle.y, rectangle.width, rectangle.height };
}

static Rectangle AppFromRect(KC_Rect rectangle)
{
    return (Rectangle){ rectangle.x, rectangle.y, rectangle.width, rectangle.height };
}

static const char *AppDefaultSlot(int id)
{
    if (id == KC_EXPLORER_WINDOW) return "explorer";
    if (id == KC_EDITOR_WINDOW) return "editor";
    return "terminal";
}

static KC_WindowPlacement *AppPlacement(int id)
{
    for (int i = 0; i < APP.workspace.window_count; i++) {
        if (APP.workspace.windows[i].id == id) return &APP.workspace.windows[i];
    }
    return NULL;
}

static KC_WindowRuntime *AppRuntime(int id)
{
    for (int i = 0; i < 3; i++)
        if (APP.window_runtime[i].id == id) return &APP.window_runtime[i];
    return NULL;
}

static void AppApplyWindowPlacement(int id)
{
    GUI_Window *window = GUI_GetWindow(id);
    KC_WindowPlacement *placement = AppPlacement(id);
    KC_Rect region = AppToRect(AppWindowLimits());
    KC_Rect shape;
    if (window == NULL || placement == NULL || APP.workspace.version < 2) return;
    if (placement->docked) {
        int slot = kc_layout_slot_index(placement->slot);
        const KC_LayoutSlot *layout_slot = kc_layout_slot(slot);
        if (layout_slot != NULL) shape = kc_layout_from_normalized(layout_slot->rect, region);
        else placement->docked = false;
    }
    if (!placement->docked) {
        shape = kc_layout_from_normalized((KC_Rect){ placement->x, placement->y,
            placement->width, placement->height }, region);
        shape = kc_layout_keep_inside(shape, region);
    }
    window->shape = AppFromRect(shape);
}

static void AppOpenWindow(int id, const char *title, void (*contents)(GUI_Window *), Rectangle shape)
{
    GUI_WindowOpt options = GUI_MakeWindowOpt(id, contents);
    options.title = title;
    options.focused_face = false;
    options.colors = id == KC_TERMINAL_WINDOW ? EGUI_ThemeColor_Green : EGUI_ThemeColor_Gray;
    options.shape = shape;
    GUI_OpenWindowOpt(options);
    if (id >= KC_EXPLORER_WINDOW && id <= KC_TERMINAL_WINDOW) AppApplyWindowPlacement(id);
}

static void AppOpenMainWindows(void)
{
    float width = (float)GetScreenWidth();
    float height = (float)GetScreenHeight() - KC_TOP_H - KC_BOTTOM_H;
    AppOpenWindow(KC_EXPLORER_WINDOW, "Project", ExplorerContents,
        (Rectangle){ 0, KC_TOP_H, width * 0.25f, height * 0.62f });
    AppOpenWindow(KC_EDITOR_WINDOW, "Editor", EditorContents,
        (Rectangle){ width * 0.24f, KC_TOP_H, width * 0.76f, height * 0.70f });
    AppOpenWindow(KC_TERMINAL_WINDOW, "Terminal / Claude", TerminalContents,
        (Rectangle){ 0, KC_TOP_H + height * 0.68f, width, height * 0.32f });
}

static void AppPrepareWorkspaceWindows(void)
{
    bool fresh = APP.workspace.window_count == 0;
    KC_Rect region = AppToRect(AppWindowLimits());
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        GUI_Window *window = GUI_GetWindow(id);
        if (window == NULL) continue;
        KC_WindowPlacement *placement = AppPlacement(id);
        if (placement == NULL && APP.workspace.window_count < 8) {
            placement = &APP.workspace.windows[APP.workspace.window_count++];
            memset(placement, 0, sizeof(*placement));
            placement->id = id;
            placement->docked = true;
            KC_Rect normalized = kc_layout_to_normalized(AppToRect(window->shape), region);
            placement->x = normalized.x;
            placement->y = normalized.y;
            placement->width = normalized.width;
            placement->height = normalized.height;
        } else if (placement != NULL && APP.workspace.version < 2) {
            KC_Rect normalized = kc_layout_to_normalized((KC_Rect){ placement->x,
                placement->y, placement->width, placement->height }, region);
            placement->x = normalized.x;
            placement->y = normalized.y;
            placement->width = normalized.width;
            placement->height = normalized.height;
        }
        if (placement == NULL) continue;
        if (fresh) placement->docked = true;
        if (kc_layout_slot_index(placement->slot) < 0)
            snprintf(placement->slot, sizeof(placement->slot), "%s", AppDefaultSlot(id));
    }
    APP.workspace.version = 2;
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        AppApplyWindowPlacement(id);
        KC_WindowRuntime *runtime = &APP.window_runtime[id - KC_EXPLORER_WINDOW];
        runtime->id = id;
        runtime->last_shape = GUI_GetWindow(id)->shape;
        runtime->moving = false;
    }
}

static void AppApplyDockedShapes(void)
{
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        KC_WindowPlacement *placement = AppPlacement(id);
        if (placement != NULL && placement->docked) AppApplyWindowPlacement(id);
    }
}

static void AppDockAll(void)
{
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        KC_WindowPlacement *placement = AppPlacement(id);
        GUI_Window *window = GUI_GetWindow(id);
        if (placement == NULL || window == NULL) continue;
        placement->docked = true;
        snprintf(placement->slot, sizeof(placement->slot), "%s", AppDefaultSlot(id));
        AppApplyWindowPlacement(id);
        AppRuntime(id)->last_shape = window->shape;
    }
    AppStatus("Panels docked; drag a title to a target, or hold Shift to keep it floating");
}

static int AppDockTarget(Rectangle *slot_shape)
{
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) return -1;
    Vector2 mouse = GetMousePosition();
    KC_Rect region = AppToRect(AppWindowLimits());
    int slot = kc_layout_slot_at(region, mouse.x, mouse.y);
    const KC_LayoutSlot *layout_slot = kc_layout_slot(slot);
    if (layout_slot == NULL) return -1;
    KC_Rect canvas = kc_layout_from_normalized(layout_slot->rect, region);
    if (!kc_rect_contains(kc_layout_slot_target(canvas), mouse.x, mouse.y)) return -1;
    if (slot_shape != NULL) *slot_shape = AppFromRect(canvas);
    return slot;
}

static KC_WindowPlacement *AppDockedAt(const char *slot, int except_id)
{
    for (int i = 0; i < APP.workspace.window_count; i++) {
        KC_WindowPlacement *placement = &APP.workspace.windows[i];
        if (placement->id != except_id && placement->docked &&
            strcmp(placement->slot, slot) == 0 && GUI_GetWindow(placement->id) != NULL)
            return placement;
    }
    return NULL;
}

static void AppDropWindow(KC_WindowRuntime *runtime, KC_WindowPlacement *placement,
                          GUI_Window *window)
{
    Rectangle slot_shape;
    int slot = AppDockTarget(&slot_shape);
    if (slot < 0) {
        KC_Rect shape = kc_layout_keep_inside(AppToRect(window->shape),
            AppToRect(AppWindowLimits()));
        window->shape = AppFromRect(shape);
        placement->docked = false;
        AppStatus("Panel floating; drag its title onto a blue target to dock it");
        return;
    }
    const char *slot_id = kc_layout_slot(slot)->id;
    KC_WindowPlacement *other = AppDockedAt(slot_id, placement->id);
    if (other != NULL) {
        other->docked = runtime->drag_was_docked;
        snprintf(other->slot, sizeof(other->slot), "%s", runtime->drag_slot);
        if (!runtime->drag_was_docked) {
            other->x = runtime->drag_rect.x;
            other->y = runtime->drag_rect.y;
            other->width = runtime->drag_rect.width;
            other->height = runtime->drag_rect.height;
        }
        AppApplyWindowPlacement(other->id);
        AppRuntime(other->id)->last_shape = GUI_GetWindow(other->id)->shape;
        AppStatus("Docked panel and swapped the occupied slot");
    } else AppStatus("Panel docked in %s", slot_id);
    placement->docked = true;
    snprintf(placement->slot, sizeof(placement->slot), "%s", slot_id);
    window->shape = slot_shape;
}

static bool AppDrawDockPreview(void)
{
    bool moving = GUI_CTX.temp->window_current_action == EGUI_WindowAction_Moving;
    int id = GUI_CTX.state->z_index[0];
    if (!moving || id < KC_EXPLORER_WINDOW || id > KC_TERMINAL_WINDOW) return false;
    KC_Rect region = AppToRect(AppWindowLimits());
    for (int i = 0; i < KC_LAYOUT_SLOT_COUNT; i++) {
        KC_Rect slot = kc_layout_from_normalized(kc_layout_slot(i)->rect, region);
        DrawRectangleLinesEx(AppFromRect(slot), 1.0f, ColorAlpha(SKYBLUE, 0.5f));
        DrawRectangleRec(AppFromRect(kc_layout_slot_target(slot)), ColorAlpha(SKYBLUE, 0.18f));
    }
    Rectangle target;
    if (AppDockTarget(&target) >= 0) {
        DrawRectangleRec(target, ColorAlpha(SKYBLUE, 0.25f));
        DrawRectangleLinesEx(target, 3.0f, SKYBLUE);
    }
    return true;
}

static void AppUpdateDocking(void)
{
    KC_Rect region = AppToRect(AppWindowLimits());
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        GUI_Window *window = GUI_GetWindow(id);
        KC_WindowPlacement *placement = AppPlacement(id);
        KC_WindowRuntime *runtime = AppRuntime(id);
        if (window == NULL || placement == NULL || runtime == NULL) continue;
        bool front = GUI_CTX.state->z_index[0] == id;
        bool moving = front && GUI_CTX.temp->window_current_action == EGUI_WindowAction_Moving;
        bool resizing = front && GUI_CTX.temp->window_current_action == EGUI_WindowAction_Resizing;
        if (moving && !runtime->moving) {
            runtime->drag_was_docked = placement->docked;
            snprintf(runtime->drag_slot, sizeof(runtime->drag_slot), "%s", placement->slot);
            runtime->drag_rect = (KC_Rect){ placement->x, placement->y,
                placement->width, placement->height };
        }
        bool dropped = runtime->moving && !moving;
        bool changed = memcmp(&window->shape, &runtime->last_shape, sizeof(Rectangle)) != 0;
        if (changed && (moving || resizing)) {
            KC_Rect normalized = kc_layout_to_normalized(AppToRect(window->shape), region);
            placement->docked = false;
            placement->x = normalized.x;
            placement->y = normalized.y;
            placement->width = normalized.width;
            placement->height = normalized.height;
        }
        if (dropped) AppDropWindow(runtime, placement, window);
        runtime->moving = moving;
        runtime->last_shape = window->shape;
    }
}

static void AppCaptureWorkspace(void)
{
    if (!APP.project_open) return;
    APP.workspace.version = 2;
    APP.workspace.file_count = 0;
    APP.workspace.selected_file = APP.selected_document;
    for (int i = 0; i < APP.document_count && i < KC_MAX_OPEN_FILES; i++) {
        snprintf(APP.workspace.files[APP.workspace.file_count++], KC_PATH_MAX, "%s",
            APP.documents[i].path);
    }
    for (int id = KC_EXPLORER_WINDOW; id <= KC_TERMINAL_WINDOW; id++) {
        GUI_Window *window = GUI_GetWindow(id);
        KC_WindowPlacement *saved = AppPlacement(id);
        if (window == NULL || saved == NULL || saved->docked) continue;
        KC_Rect normalized = kc_layout_to_normalized(AppToRect(window->shape),
            AppToRect(AppWindowLimits()));
        saved->x = normalized.x;
        saved->y = normalized.y;
        saved->width = normalized.width;
        saved->height = normalized.height;
    }
    kc_workspace_save(APP.project, &APP.workspace);
}

static void AppCloseDocuments(void)
{
    for (int i = 0; i < APP.document_count; i++) kc_document_close(&APP.documents[i]);
    APP.document_count = 0;
    APP.selected_document = -1;
}

static bool AppOpenDocument(const char *path)
{
    char resolved[KC_PATH_MAX];
    struct stat status;
    if (!APP.project_open || realpath(path, resolved) == NULL || !kc_path_inside(APP.project, resolved) ||
        stat(resolved, &status) != 0 || !S_ISREG(status.st_mode)) {
        AppStatus("Cannot open file outside the project: %s", path);
        return false;
    }
    for (int i = 0; i < APP.document_count; i++) {
        if (!strcmp(APP.documents[i].path, resolved)) {
            APP.selected_document = i;
            GUI_RestoreWindow(KC_EDITOR_WINDOW);
            return true;
        }
    }
    if (APP.document_count == KC_MAX_DOCUMENTS) {
        AppStatus("Document limit reached (%d)", KC_MAX_DOCUMENTS);
        return false;
    }
    if (!kc_document_open(&APP.documents[APP.document_count], resolved)) {
        AppStatus("File is not readable text or exceeds %d MiB: %s", KC_DOCUMENT_CAP / 1024 / 1024, path);
        return false;
    }
    APP.selected_document = APP.document_count++;
    APP.highlight = false;
    GUI_RestoreWindow(KC_EDITOR_WINDOW);
    AppStatus("Opened %s", resolved);
    return true;
}

static bool AppOpenProject(const char *path)
{
    char normalized[KC_PATH_MAX];
    KC_Workspace loaded;
    if (!kc_normalize_directory(path, normalized, sizeof(normalized))) {
        AppStatus("Not a readable project directory: %s", path);
        return false;
    }
    if (APP.project_open) AppCaptureWorkspace();
    AppCloseDocuments();
    snprintf(APP.project, sizeof(APP.project), "%s", normalized);
    snprintf(APP.project_input, sizeof(APP.project_input), "%s", normalized);
    APP.project_open = true;
    APP.expanded_count = 0;
    APP.selected_path[0] = '\0';
    kc_explorer_scan(&APP.explorer, APP.project);
    kc_commands_load(APP.project, &APP.commands);
    kc_history_add(&APP.history, APP.project);
    kc_history_save(&APP.history);
    kc_workspace_load(APP.project, &loaded);
    APP.workspace = loaded;
    AppOpenMainWindows();
    AppPrepareWorkspaceWindows();
    for (int i = 0; i < loaded.file_count; i++) AppOpenDocument(loaded.files[i]);
    if (loaded.selected_file >= 0 && loaded.selected_file < APP.document_count)
        APP.selected_document = loaded.selected_file;
    GUI_RemoveWindow(KC_LAUNCHER_WINDOW);
    AppStatus("Project: %s (%d files indexed)", APP.project, APP.explorer.count);
    return true;
}

static void AppSaveDocument(KC_Document *document)
{
    if (document == NULL) return;
    if (document->conflict) {
        AppStatus("External conflict: choose Reload or arm Overwrite in the editor");
        return;
    }
    if (kc_document_save(document)) AppStatus("Saved %s", document->path);
    else AppStatus("Save failed: %s", document->path);
}

static void AppSaveAll(void)
{
    int saved = 0;
    for (int i = 0; i < APP.document_count; i++) {
        if (APP.documents[i].dirty && !APP.documents[i].conflict && kc_document_save(&APP.documents[i])) saved++;
    }
    AppStatus("Saved %d document(s); conflicts were left untouched", saved);
}

static bool AppIsExpanded(const char *path)
{
    for (int i = 0; i < APP.expanded_count; i++) if (!strcmp(APP.expanded[i], path)) return true;
    return false;
}

static void AppToggleExpanded(const char *path)
{
    for (int i = 0; i < APP.expanded_count; i++) {
        if (!strcmp(APP.expanded[i], path)) {
            memmove(&APP.expanded[i], &APP.expanded[i + 1],
                (size_t)(APP.expanded_count - i - 1) * sizeof(APP.expanded[0]));
            APP.expanded_count--;
            return;
        }
    }
    if (APP.expanded_count < KC_EXPANDED)
        snprintf(APP.expanded[APP.expanded_count++], KC_PATH_MAX, "%s", path);
}

static bool AppEntryVisible(const KC_ExplorerEntry *entry)
{
    char parent[KC_PATH_MAX];
    char *slash;
    if (entry->depth == 0) return true;
    snprintf(parent, sizeof(parent), "%s", entry->path);
    slash = strrchr(parent, '/');
    if (slash == NULL) return false;
    *slash = '\0';
    while (strlen(parent) > strlen(APP.project)) {
        if (!AppIsExpanded(parent)) return false;
        slash = strrchr(parent, '/');
        if (slash == NULL) break;
        *slash = '\0';
    }
    return true;
}

static void AppRefreshExplorer(void)
{
    if (kc_explorer_scan(&APP.explorer, APP.project))
        AppStatus("Project refreshed: %d entries", APP.explorer.count);
}

static int AppAcquireTerminal(void)
{
    for (int i = 0; i < KC_TERMINALS; i++) {
        int candidate = (APP.selected_terminal + 1 + i) % KC_TERMINALS;
        if (!APP.terminals[candidate].running) return candidate;
    }
    return (APP.selected_terminal + 1) % KC_TERMINALS;
}

static void AppRunTerminal(const char *title, const char *command)
{
    int index;
    if (!APP.project_open) { AppStatus("Open a project first"); return; }
    index = AppAcquireTerminal();
    if (APP.terminals[index].running) kc_terminal_stop(&APP.terminals[index]);
    kc_terminal_close(&APP.terminals[index]);
    kc_terminal_init(&APP.terminals[index]);
    if (kc_terminal_spawn(&APP.terminals[index], title, command, APP.project, 30, 120)) {
        APP.selected_terminal = index;
        AppOpenWindow(KC_TERMINAL_WINDOW, "Terminal / Claude", TerminalContents,
            (Rectangle){ 0, 500, (float)GetScreenWidth(), 300 });
        GUI_RestoreWindow(KC_TERMINAL_WINDOW);
        AppStatus("Started %s: %s", title, command);
    } else AppStatus("Could not start PTY for %s", title);
}

static void AppSendTerminal(const char *bytes, size_t size)
{
    KC_Terminal *terminal = &APP.terminals[APP.selected_terminal];
    if (!kc_terminal_write(terminal, bytes, size)) AppStatus("Terminal is not running");
}

static void AppPoll(void)
{
    double now = GetTime();
    for (int i = 0; i < KC_TERMINALS; i++) kc_terminal_poll(&APP.terminals[i]);
    if (APP.project_open && now >= APP.next_file_poll) {
        for (int i = 0; i < APP.document_count; i++) {
            bool was_dirty = APP.documents[i].dirty;
            if (kc_document_poll_external(&APP.documents[i])) {
                if (was_dirty) AppStatus("Conflict: %s changed on disk", APP.documents[i].path);
                else AppStatus("Reloaded external change: %s", APP.documents[i].path);
            }
        }
        kc_explorer_scan(&APP.explorer, APP.project);
        APP.next_file_poll = now + 1.0;
    }
    if (APP.project_open && now >= APP.next_workspace_save) {
        AppCaptureWorkspace();
        APP.next_workspace_save = now + 5.0;
    }
}

static void ExplorerContents(GUI_Window *window)
{
    (void)window;
    GUI_GridForCols(3, 28);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Refresh", NULL)) AppRefreshExplorer();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "New file", NULL)) {
        if (kc_file_create(APP.project, APP.file_path, false)) AppRefreshExplorer();
        else AppStatus("Could not create file (use a project-relative path)");
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "New dir", NULL)) {
        if (kc_file_create(APP.project, APP.file_path, true)) AppRefreshExplorer();
        else AppStatus("Could not create directory");
    }
    GUI_GridForXY(0, 28, 0);
    GUI_Input(GUI_MakeBox(GUI_GridNextY()), APP.file_path, APP.file_path,
        sizeof(APP.file_path), EGUI_Input_Text);
    if (APP.selected_path[0] != '\0') {
        const char *relative = APP.selected_path + strlen(APP.project) + 1;
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("Selected: %s", relative));
        GUI_GridForCols(2, 28);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), APP.file_action == 1 ? "Confirm rename" : "Rename...", NULL)) {
            if (APP.file_action == 1) {
                if (kc_file_rename(APP.project, relative, APP.rename_path)) {
                    APP.file_action = 0;
                    APP.selected_path[0] = '\0';
                    AppRefreshExplorer();
                } else AppStatus("Rename failed; destination must not exist");
            } else {
                APP.file_action = 1;
                snprintf(APP.rename_path, sizeof(APP.rename_path), "%s", relative);
            }
        }
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red),
                APP.file_action == 2 ? "CONFIRM DELETE" : "Delete...", NULL)) {
            if (APP.file_action == 2) {
                if (kc_file_delete_empty(APP.project, relative)) {
                    APP.file_action = 0;
                    APP.selected_path[0] = '\0';
                    AppRefreshExplorer();
                } else AppStatus("Delete failed: only files and empty directories are allowed");
            } else APP.file_action = 2;
        }
        GUI_GridForXY(0, 28, 0);
        if (APP.file_action == 1)
            GUI_Input(GUI_MakeBox(GUI_GridNextY()), APP.rename_path, APP.rename_path,
                sizeof(APP.rename_path), EGUI_Input_Text);
    }
    GUI_GridForXY(0, 24, 0);
    for (int i = 0; i < APP.explorer.count; i++) {
        KC_ExplorerEntry *entry = &APP.explorer.entries[i];
        char label[KC_NAME_MAX + 80];
        if (!AppEntryVisible(entry)) continue;
        snprintf(label, sizeof(label), "%*s%s %s", entry->depth * 2, "",
            entry->is_dir ? (AppIsExpanded(entry->path) ? "[-]" : "[+]") : "   ", entry->name);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextY()), label, NULL)) {
            snprintf(APP.selected_path, sizeof(APP.selected_path), "%s", entry->path);
            APP.file_action = 0;
            if (entry->is_dir) AppToggleExpanded(entry->path);
            else AppOpenDocument(entry->path);
        }
    }
}

static int AppSearchMatches(const char *text, const char *needle)
{
    int matches = 0;
    size_t length = strlen(needle);
    if (length == 0) return 0;
    while ((text = strstr(text, needle)) != NULL) { matches++; text += length; }
    return matches;
}

static Color AppSyntaxColor(const char *line, KC_Language language)
{
    char *start = (char *)line;
    while (*start == ' ' || *start == '\t') start++;
    if ((language == KC_LANG_C || language == KC_LANG_CPP) && (!strncmp(start, "//", 2) || !strncmp(start, "/*", 2)))
        return GUI_GetThemeColors(EGUI_ThemeColor_Green).tx_color_0;
    if (language == KC_LANG_SHELL && *start == '#') return GUI_GetThemeColors(EGUI_ThemeColor_Green).tx_color_0;
    if (language == KC_LANG_MARKDOWN && *start == '#') return GUI_GetThemeColors(EGUI_ThemeColor_Abstractica).tx_color_0;
    if (language == KC_LANG_CONFIG && (*start == '[' || *start == '#')) return GUI_GetThemeColors(EGUI_ThemeColor_Green).tx_color_0;
    if (strchr(start, '"') != NULL || strchr(start, '\'') != NULL)
        return GUI_GetThemeColors(EGUI_ThemeColor_Red).tx_color_0;
    if (strstr(start, "int ") || strstr(start, "void ") || strstr(start, "struct ") ||
        strstr(start, "return ") || strstr(start, "if (") || strstr(start, "for ("))
        return GUI_GetThemeColors(EGUI_ThemeColor_Abstractica).tx_color_0;
    return GUI_GetThemeColors(EGUI_ThemeColor_Gray).tx_color_0;
}

static void AppDrawHighlighted(KC_Document *document, Rectangle shape)
{
    const char *cursor = document->text;
    float line_height = GUI_TextLineHeight(GUI_GetFont());
    int line_number = 1;
    while (*cursor != '\0') {
        char line[2048], number[16];
        const char *end = strchr(cursor, '\n');
        size_t length = end == NULL ? strlen(cursor) : (size_t)(end - cursor);
        if (length >= sizeof(line)) length = sizeof(line) - 1;
        memcpy(line, cursor, length);
        line[length] = '\0';
        snprintf(number, sizeof(number), "%4d", line_number++);
        GUI_DrawAdjustedTextEx(number, (Vector2){ shape.x + 3, shape.y },
            GUI_GetThemeColors(EGUI_ThemeColor_Gray).tx_color_1, 1.0f, GUI_GetFont());
        GUI_DrawAdjustedTextEx(line, (Vector2){ shape.x + 50, shape.y },
            AppSyntaxColor(line, document->language), 1.0f, GUI_GetFont());
        shape.y += line_height;
        if (end == NULL) break;
        cursor = end + 1;
    }
}

static void EditorContents(GUI_Window *window)
{
    KC_Document *document;
    (void)window;
    if (APP.document_count == 0 || APP.selected_document < 0) {
        GUI_GridForY(32);
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Open a source or text file from the Project window.");
        return;
    }
    GUI_GridForXY(120, 28, 0);
    for (int i = 0; i < APP.document_count; i++) {
        if (i > 0 && i % 5 == 0) GUI_GridForXY(120, 28, 0);
        char label[80];
        snprintf(label, sizeof(label), "%s%s", kc_basename(APP.documents[i].path), APP.documents[i].dirty ? " *" : "");
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), i == APP.selected_document ? EGUI_ThemeColor_Green : EGUI_ThemeColor_Gray), label, NULL))
            APP.selected_document = i;
    }
    document = &APP.documents[APP.selected_document];
    GUI_GridForCols(6, 28);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL)) AppSaveDocument(document);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Undo", NULL)) kc_document_undo(document);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Redo", NULL)) kc_document_redo(document);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), APP.highlight ? "Edit" : "Highlight", NULL)) APP.highlight = !APP.highlight;
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Close", NULL)) {
        if (!document->dirty || APP.close_armed) {
            kc_document_close(document);
            memmove(document, document + 1, (size_t)(APP.document_count - APP.selected_document - 1) * sizeof(*document));
            APP.document_count--;
            if (APP.selected_document >= APP.document_count) APP.selected_document = APP.document_count - 1;
            APP.close_armed = false;
            return;
        }
        APP.close_armed = true;
        AppStatus("Unsaved file: press Close again to discard, or Save");
    }
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), kc_language_name(document->language));
    GUI_GridForCols(3, 28);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), "Find:");
    GUI_Input(GUI_MakeBox(GUI_GridNextX()), APP.search, APP.search, sizeof(APP.search), EGUI_Input_Text);
    GUI_Text(GUI_MakeBox(GUI_GridNextX()), TextFormat("%d match(es)", AppSearchMatches(document->text, APP.search)));
    if (document->conflict) {
        GUI_GridForCols(3, 30);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "EXTERNAL CHANGE");
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Reload disk", NULL)) kc_document_reload(document);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red),
                APP.file_action == 3 ? "CONFIRM OVERWRITE" : "Overwrite...", NULL)) {
            if (APP.file_action == 3) { document->conflict = false; AppSaveDocument(document); APP.file_action = 0; }
            else APP.file_action = 3;
        }
    }
    {
        int lines = kc_document_line_count(document);
        float line_height = GUI_TextLineHeight(GUI_GetFont());
        float editor_height = (float)lines * line_height + 18;
        if (editor_height < window->workspace.height - 100) editor_height = window->workspace.height - 100;
        GUI_GridForXY(0, editor_height, 0);
        Rectangle area = GUI_GridNextY();
        if (APP.highlight) {
            AppDrawHighlighted(document, area);
        } else {
            for (int i = 0; i < lines; i++) {
                char number[16];
                snprintf(number, sizeof(number), "%4d", i + 1);
                GUI_DrawAdjustedTextEx(number, (Vector2){ area.x + 3, area.y + i * line_height },
                    GUI_GetThemeColors(EGUI_ThemeColor_Gray).tx_color_1, 1.0f, GUI_GetFont());
            }
            area.x += 48;
            area.width -= 48;
            GUI_Input(GUI_MakeBox(area), document, document->text, (int)document->capacity, EGUI_Input_Multi);
            kc_document_sync_edit(document);
        }
    }
}

static Color AppTerminalColor(KC_TermColor color)
{
    switch (color) {
    case KC_TERM_RED: return GUI_GetThemeColors(EGUI_ThemeColor_Red).tx_color_0;
    case KC_TERM_GREEN: return GUI_GetThemeColors(EGUI_ThemeColor_Green).tx_color_0;
    case KC_TERM_BLUE: case KC_TERM_MAGENTA: case KC_TERM_CYAN:
        return GUI_GetThemeColors(EGUI_ThemeColor_Abstractica).tx_color_0;
    case KC_TERM_YELLOW: return GUI_GetThemeColors(EGUI_ThemeColor_Red).tx_color_1;
    case KC_TERM_BLACK: return GUI_GetThemeColors(EGUI_ThemeColor_Gray).bg_color_3;
    default: return GUI_GetThemeColors(EGUI_ThemeColor_Gray).tx_color_0;
    }
}

static void AppRawTerminalInput(void)
{
    bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    int codepoint;
    if (!APP.raw_terminal || !GUI_IsCurrentWindowTarget(KC_TERMINAL_WINDOW) ||
        GUI_GetWindowZ(KC_TERMINAL_WINDOW) != 0) return;
    if (control && IsKeyPressed(KEY_C)) { char byte = 3; AppSendTerminal(&byte, 1); }
    if (control && IsKeyPressed(KEY_D)) { char byte = 4; AppSendTerminal(&byte, 1); }
    if (IsKeyPressed(KEY_ENTER)) AppSendTerminal("\r", 1);
    if (IsKeyPressed(KEY_BACKSPACE)) { char byte = 0x7f; AppSendTerminal(&byte, 1); }
    if (IsKeyPressed(KEY_ESCAPE)) AppSendTerminal("\033", 1);
    if (IsKeyPressed(KEY_UP)) AppSendTerminal("\033[A", 3);
    if (IsKeyPressed(KEY_DOWN)) AppSendTerminal("\033[B", 3);
    if (IsKeyPressed(KEY_RIGHT)) AppSendTerminal("\033[C", 3);
    if (IsKeyPressed(KEY_LEFT)) AppSendTerminal("\033[D", 3);
    if (IsKeyPressed(KEY_TAB)) AppSendTerminal(IsKeyDown(KEY_LEFT_SHIFT) ? "\033[Z" : "\t",
        IsKeyDown(KEY_LEFT_SHIFT) ? 3 : 1);
    while ((codepoint = GetCharPressed()) > 0) {
        int length = 0;
        const char *utf8;
        if (control) continue;
        utf8 = CodepointToUTF8(codepoint, &length);
        AppSendTerminal(utf8, (size_t)length);
    }
}

static void TerminalContents(GUI_Window *window)
{
    KC_Terminal *terminal;
    GUI_GridForXY(100, 28, 0);
    for (int i = 0; i < KC_TERMINALS; i++) {
        char label[80];
        snprintf(label, sizeof(label), "%d:%s%s", i + 1,
            APP.terminals[i].title[0] ? APP.terminals[i].title : "empty", APP.terminals[i].running ? " +" : "");
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), i == APP.selected_terminal ? EGUI_ThemeColor_Green : EGUI_ThemeColor_Gray), label, NULL))
            APP.selected_terminal = i;
    }
    terminal = &APP.terminals[APP.selected_terminal];
    if (terminal->running) {
        int rows = (int)(window->workspace.height / 22.0f);
        int columns = (int)(window->workspace.width / 9.0f);
        kc_terminal_resize(terminal, rows > 3 ? rows - 3 : 1, columns > 20 ? columns : 20);
    }
    GUI_GridForCols(8, 28);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Shell", NULL))
        AppRunTerminal("shell", "exec \"${SHELL:-/bin/sh}\" -l");
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Claude", NULL))
        AppRunTerminal("claude", "command -v claude >/dev/null && exec claude || { echo 'claude is not installed or not on PATH'; exit 127; }");
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Continue", NULL))
        AppRunTerminal("claude -c", "command -v claude >/dev/null && exec claude --continue || { echo 'claude is not installed'; exit 127; }");
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Resume", NULL))
        AppRunTerminal("claude -r", "command -v claude >/dev/null && exec claude --resume || { echo 'claude is not installed'; exit 127; }");
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Stop", NULL)) kc_terminal_stop(terminal);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Copy all", NULL)) {
        char *copy = malloc(KC_TERM_LINES * KC_TERM_LINE_CAP);
        if (copy != NULL) { kc_terminal_copy_text(terminal, copy, KC_TERM_LINES * KC_TERM_LINE_CAP); SetClipboardText(copy); free(copy); }
    }
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Paste", NULL)) {
        const char *clipboard = GetClipboardText();
        if (clipboard != NULL) AppSendTerminal(clipboard, strlen(clipboard));
    }
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), APP.raw_terminal ? EGUI_ThemeColor_Green : EGUI_ThemeColor_Gray),
            APP.raw_terminal ? "RAW ON" : "Raw input", NULL)) APP.raw_terminal = !APP.raw_terminal;
    if (!APP.raw_terminal) {
        GUI_GridForCols(5, 28);
        GUI_Input(GUI_MakeBox(GUI_GridNextXn(4)), APP.terminal_input, APP.terminal_input,
            sizeof(APP.terminal_input), EGUI_Input_Text);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Send", NULL)) {
            AppSendTerminal(APP.terminal_input, strlen(APP.terminal_input));
            AppSendTerminal("\r", 1);
            APP.terminal_input[0] = '\0';
        }
    } else {
        GUI_GridForXY(0, 28, 0);
        GUI_Text(GUI_MakeBoxColor(GUI_GridNextY(), EGUI_ThemeColor_Green),
            "RAW: click this window; keys, arrows, Ctrl-C/D and Space are sent directly (use /voice for dictation)");
    }
    AppRawTerminalInput();
    GUI_GridForXY(0, 22, 0);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("cwd %s | %s | exit %d",
        terminal->cwd[0] ? terminal->cwd : APP.project,
        terminal->running ? "RUNNING" : "stopped", terminal->exit_status));
    for (int i = 0; i < terminal->line_count; i++) {
        const KC_TermLine *line = kc_terminal_line(terminal, i);
        Rectangle row = GUI_GridNextY();
        GUI_DrawAdjustedTextEx(line->text, (Vector2){ row.x + 4, row.y },
            AppTerminalColor(line->color), 1.0f, GUI_GetFont());
    }
}

static void LauncherContents(GUI_Window *window)
{
    (void)window;
    GUI_GridForY(34);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Open a directory. Projects require no Kairos-specific format.");
    GUI_Input(GUI_MakeBox(GUI_GridNextY()), APP.project_input, APP.project_input,
        sizeof(APP.project_input), EGUI_Input_Text);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextY(), EGUI_ThemeColor_Green), "Open project", NULL))
        AppOpenProject(APP.project_input);
    if (APP.history.last_project[0] != '\0' &&
        GUI_Button(GUI_MakeBox(GUI_GridNextY()), "Reopen last project", NULL))
        AppOpenProject(APP.history.last_project);
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Recent projects");
    for (int i = 0; i < APP.history.count; i++) {
        GUI_GridForCols(4, 30);
        if (GUI_Button(GUI_MakeBox(GUI_GridNextXn(3)), APP.history.items[i].path, NULL))
            AppOpenProject(APP.history.items[i].path);
        if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Remove", NULL)) {
            kc_history_remove(&APP.history, i);
            kc_history_save(&APP.history);
            i--;
        }
    }
}

static void AppDrawToolbar(void)
{
    GUI_ResetStyleDefaults();
    GUI_GridReset((Rectangle){ 0, 0, (float)GetScreenWidth(), KC_TOP_H });
    GUI_GridForCols(12, KC_TOP_H);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Project", NULL))
        AppOpenWindow(KC_LAUNCHER_WINDOW, "Project launcher", LauncherContents,
            (Rectangle){ 100, 70, 720, 500 });
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save", NULL) && APP.selected_document >= 0)
        AppSaveDocument(&APP.documents[APP.selected_document]);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Save all", NULL)) AppSaveAll();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Build", NULL)) AppRunTerminal("build", APP.commands.build);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Run", NULL)) AppRunTerminal("run", APP.commands.run);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Test", NULL)) AppRunTerminal("test", APP.commands.test);
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red), "Stop", NULL))
        kc_terminal_stop(&APP.terminals[APP.selected_terminal]);
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Shell", NULL)) AppRunTerminal("shell", "exec \"${SHELL:-/bin/sh}\" -l");
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), "Claude", NULL))
        AppRunTerminal("claude", "command -v claude >/dev/null && exec claude || { echo 'claude is not installed or not on PATH'; exit 127; }");
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green),
            "Dock all", NULL)) AppDockAll();
    if (GUI_Button(GUI_MakeBox(GUI_GridNextX()), "Refresh", NULL) && APP.project_open) AppRefreshExplorer();
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Red),
            APP.exit_armed ? "CONFIRM EXIT" : "Exit", NULL)) {
        if (!AppHasDirtyDocuments() || APP.exit_armed) APP.exit_requested = true;
        else { APP.exit_armed = true; AppStatus("Unsaved documents: Save all, or press CONFIRM EXIT"); }
    }
    GUI_GridReset((Rectangle){ 0, (float)GetScreenHeight() - KC_BOTTOM_H,
        (float)GetScreenWidth(), KC_BOTTOM_H });
    GUI_WindowBar(GUI_MakeBox((Rectangle){ 4, (float)GetScreenHeight() - KC_BOTTOM_H + 3,
        (float)GetScreenWidth() * 0.48f, KC_BOTTOM_H - 6 }));
    GUI_Text(GUI_MakeBox((Rectangle){ (float)GetScreenWidth() * 0.49f,
        (float)GetScreenHeight() - KC_BOTTOM_H + 3, (float)GetScreenWidth() * 0.50f,
        KC_BOTTOM_H - 6 }), APP.status);
}

static long AppResidentKiB(void)
{
    char line[256];
    long resident = -1;
    FILE *file = fopen("/proc/self/status", "r");
    if (file == NULL) return -1;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (sscanf(line, "VmRSS: %ld kB", &resident) == 1) break;
    }
    fclose(file);
    return resident;
}

static double AppElapsedMilliseconds(struct timespec start, struct timespec end)
{
    return (double)(end.tv_sec - start.tv_sec) * 1000.0 +
        (double)(end.tv_nsec - start.tv_nsec) / 1000000.0;
}

static void AppDrawSplash(Texture2D texture, float opacity)
{
    float screen_width = (float)GetScreenWidth();
    float screen_height = (float)GetScreenHeight();
    float scale_x = screen_width / (float)texture.width;
    float scale_y = screen_height / (float)texture.height;
    float scale = scale_x < scale_y ? scale_x : scale_y;
    Rectangle destination = {
        (screen_width - (float)texture.width * scale) * 0.5f,
        (screen_height - (float)texture.height * scale) * 0.5f,
        (float)texture.width * scale,
        (float)texture.height * scale
    };
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, opacity));
    DrawTexturePro(texture, (Rectangle){ 0, 0, (float)texture.width, (float)texture.height },
        destination, (Vector2){ 0, 0 }, 0.0f, Fade(WHITE, opacity));
}

static bool AppPrepareAssets(void)
{
    char executable[KC_PATH_MAX], gui_root[KC_PATH_MAX];
    ssize_t length;
    length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
    if (length <= 0) return false;
    executable[length] = '\0';
    snprintf(gui_root, sizeof(gui_root), "%s", executable);
    for (int i = 0; i < 3; i++) {
        char *slash = strrchr(gui_root, '/');
        if (slash == NULL) return false;
        *slash = '\0';
    }
    if (snprintf(executable, sizeof(executable), "%s/lib/imkairos", gui_root) >= (int)sizeof(executable)) return false;
    return chdir(executable) == 0;
}

int main(int argc, char **argv)
{
    bool assets_ready;
    Texture2D splash_texture = { 0 };
    double splash_started;
    struct timespec process_start, first_frame;
    int rendered_frames = 0;
    double startup_ms = 0.0;
    clock_gettime(CLOCK_MONOTONIC, &process_start);
    memset(&APP, 0, sizeof(APP));
    APP.selected_document = -1;
    APP.selected_terminal = 0;
    for (int i = 0; i < KC_TERMINALS; i++) kc_terminal_init(&APP.terminals[i]);
    {
        char *cwd = getcwd(NULL, 0);
        if (cwd == NULL) return 1;
        snprintf(APP.launch_directory, sizeof(APP.launch_directory), "%s", cwd);
        snprintf(APP.project_input, sizeof(APP.project_input), "%s", cwd);
        free(cwd);
    }
    assets_ready = AppPrepareAssets();
    if (!assets_ready) {
        fprintf(stderr, "Cannot locate lib/imkairos assets relative to the executable.\n");
        return 1;
    }
    InitArtWorkingDirectory();
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 800, "Kairos Commander");
    SetTargetFPS(60);
    HideCursor();
    splash_texture = LoadTexture(BROKY_AI_ROOT "/commander.png");
    splash_started = GetTime();
    GUI_STATE = GUI_MakeStateDefault((Vector2){ (float)GetMonitorWidth(0), (float)GetMonitorHeight(0) });
    GUI_SETUP = GUI_LoadSetupDefault();
    GUI_TEMP = GUI_MakeTempDefault();
    GUI_SetContext(&GUI_STATE, &GUI_SETUP, &GUI_TEMP);
    chdir(APP.launch_directory);
    kc_history_load(&APP.history);
    AppStatus("Kairos Commander ready");
    if (argc > 1) AppOpenProject(argv[1]);
    else if (APP.history.last_project[0] != '\0') AppOpenProject(APP.history.last_project);
    else AppOpenWindow(KC_LAUNCHER_WINDOW, "Project launcher", LauncherContents,
        (Rectangle){ 100, 70, 720, 500 });

    while (!APP.exit_requested) {
        Rectangle limits = AppWindowLimits();
        AppPoll();
        AppApplyDockedShapes();
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_S)) {
            if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) AppSaveAll();
            else if (APP.selected_document >= 0) AppSaveDocument(&APP.documents[APP.selected_document]);
        }
        BeginTextureMode(GUI_STATE.buffer);
        ClearBackground(GUI_GetThemeColors(EGUI_ThemeColor_Abstractica).bg_color_3);
        GUI_BeginDraw(EGUI_Cursor_Default);
            GUI_UpdateAndDrawWindows(limits);
            AppDrawDockPreview();
            AppDrawToolbar();
        GUI_EndDraw();
        EndTextureMode();
        BeginDrawing();
            ClearBackground(BLACK);
            DrawTextureRec(GUI_STATE.buffer.texture, FlipYRec(GetSourceRec(GUI_STATE.buffer.texture)),
                (Vector2){ 0, 0 }, WHITE);
            double splash_elapsed = GetTime() - splash_started;
            if (IsTextureValid(splash_texture) && splash_elapsed < KC_SPLASH_SECONDS) {
                float opacity = 1.0f;
                if (splash_elapsed > KC_SPLASH_SECONDS - KC_SPLASH_FADE)
                    opacity = (float)((KC_SPLASH_SECONDS - splash_elapsed) / KC_SPLASH_FADE);
                AppDrawSplash(splash_texture, opacity);
            } else GUI_DrawCursor();
        EndDrawing();
        AppUpdateDocking();
        rendered_frames++;
        if (rendered_frames == 1) {
            clock_gettime(CLOCK_MONOTONIC, &first_frame);
            startup_ms = AppElapsedMilliseconds(process_start, first_frame);
        } else if (rendered_frames == 60) {
            fprintf(stderr, "KAIROS_METRICS startup_ms=%.1f idle_rss_kib=%ld\n",
                startup_ms, AppResidentKiB());
        }
        if (WindowShouldClose()) {
            if (AppHasDirtyDocuments()) AppStatus("Unsaved documents: use Save all or the Exit confirmation");
            else APP.exit_requested = true;
        }
    }
    AppCaptureWorkspace();
    kc_history_save(&APP.history);
    AppCloseDocuments();
    for (int i = 0; i < KC_TERMINALS; i++) kc_terminal_close(&APP.terminals[i]);
    if (IsTextureValid(splash_texture)) UnloadTexture(splash_texture);
    GUI_UnloadSetup(&GUI_SETUP);
    GUI_UnloadState(&GUI_STATE);
    CloseWindow();
    return 0;
}
