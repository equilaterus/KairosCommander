#pragma once
// > MODULE: PROJECT
// A project is a directory. What Kairos Commander remembers about it lives
// in its own configuration directory, never in the project:
//
//   $XDG_CONFIG_HOME/kairos-commander/       (or ~/.config/kairos-commander)
//       settings.ini                         window, font scale
//       gui.ini                              ImKairos's settings (GUI_LoadSettings), optional
//       history.ini                          recent projects, the last one
//       workspaces/<hash>.ini                open files, layout, per project
//
// The only file read from a project is the optional .kairos-commander.ini,
// with its build, run, test and clean commands.
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// The desk's columns at first, and again with Options > Reset layout
#define KC_SIDE_WIDTH       0.26f
#define KC_ORBIT_HEIGHT     0.5f
#define KC_RENEW_AT         100         // Thousands of tokens: settings' renew_at
#define KC_RENEW_COLD_AT    50          // and renew_cold_at
#define KC_AGENTS_SPLIT     0.5f        // The two cockpits the same width; the right column narrower
#define KC_PATH_MAX         4096
#define KC_MAX_RECENTS      16
#define KC_MAX_OPEN_FILES   32
#define KC_COMMAND_MAX      512
#define KC_PROJECT_INI      ".kairos-commander.ini"

// > TYPES
typedef struct {
    char            path[KC_PATH_MAX];
    int64_t         opened_at;
} KC_Recent;

typedef struct {
    KC_Recent       items[KC_MAX_RECENTS];     // Most recent first
    int             count;
    char            last[KC_PATH_MAX];
} KC_History;

typedef struct {
    char            build[KC_COMMAND_MAX];
    char            run[KC_COMMAND_MAX];
    char            test[KC_COMMAND_MAX];
    char            clean[KC_COMMAND_MAX];
    bool            from_file;                  // Read from .kairos-commander.ini, not guessed
} KC_Commands;

// A window of the IDE: docked in a slot, or floating where the user left it
typedef struct {
    bool            docked;
    float           x, y, width, height;        // Floating shape, in pixels
    int             slot;                       // Its slot when docked (EKC_Win: its own)
} KC_Placement;

typedef enum {
    EKC_Win_Explorer,
    EKC_Win_Editor,
    EKC_Win_Terminal,
    EKC_Win_Count
} EKC_Win;

typedef struct {
    char            files[KC_MAX_OPEN_FILES][KC_PATH_MAX];
    int             file_lines[KC_MAX_OPEN_FILES];      // Cursor line of each file
    int             file_count;
    int             selected;
    // The dock slots, as fractions of the area under the toolbar: the left
    // column's width and the bottom right slot's height (the explorer's and
    // the terminal's unless they were swapped)
    float           explorer_width;
    float           terminal_height;
    KC_Placement    windows[EKC_Win_Count];
    char            expanded[64][KC_PATH_MAX];  // Explorer directories left open
    int             expanded_count;
} KC_Workspace;

typedef struct {
    int             width, height;
    int             x, y;
    bool            maximized;
    bool            fullscreen;                 // The rest is for when it is off
    bool            keep_focus;                 // In fullscreen, taken back from a window that opens
    float           font_scale;                 // Editor and terminal text: 1x, 1.5x, 2x...
    bool            pixel_font;                 // Terminals, explorer and monitors: raylib's pixel font, not Unifont
    bool            gui_unifont;                // The windows' chrome in Unifont, not ShareTech
    bool            clock_24h;                  // The menu bar's clock: 17:05, not 5:05 PM
    char            music[KC_PATH_MAX];         // Background music, looping; empty: the first file of assets/music
    float           music_volume;               // 0 is silence
    bool            music_on;                   // M or Options > Music: off keeps it silent across starts
    // The views
    float           ship_speed;                 // How fast a ship that waits bobs: 1 the default, 0 still
    bool            cockpit_art;                // A cockpit's first view: its art, or compact (the default)
    bool            whole_scale;                // The art only at whole factors (pixel-exact, with borders)
    int             renew_at;                   // Thousands of tokens of context a commander is relieved at, 0 never
    int             renew_cold_at;              // The same after an hour without an answer, when its cache is gone
    // The desk's columns: two cockpits, then the orbit over the project
    float           side_width;                 // The right column, of the screen's width
    float           orbit_height;               // The orbit, of the right column's height
    float           agents_split;               // The first cockpit, of the two columns' width
    // Steam Deck mode: the on-screen keyboard (_keyboard.h)
    bool            deck_mode;
    // The ships stopped at the plan's limit go on by themselves when it resets
    bool            wake_after_limit;
    float           keyboard_opacity;
    bool            land;                       // The desk's background: the land (_wallpaper.h), or Voronoi plates
} KC_Settings;

// > INDEX
bool    KC_ConfigPath(const char *name, char *out, size_t size);
bool    KC_NormalizeDirectory(const char *path, char *out, size_t size);
bool    KC_PathInside(const char *root, const char *path);
const char *KC_Basename(const char *path);
// Calls `entry` for every key = value; returns false if the file cannot be read
bool    KC_IniRead(const char *path, void (*entry)(const char *section, const char *key, const char *value, void *user), void *user);
bool    KC_WriteFileAtomic(const char *path, const char *text);
// FNV-1a: names the files kept per project and per unsaved document
uint64_t KC_Hash(const void *bytes, size_t size);

void    KC_HistoryLoad(KC_History *history);
bool    KC_HistorySave(const KC_History *history);
void    KC_HistoryAdd(KC_History *history, const char *path);
void    KC_HistoryRemove(KC_History *history, int index);

void    KC_WorkspaceDefault(KC_Workspace *workspace);
void    KC_WorkspaceLoad(const char *project, KC_Workspace *workspace);
bool    KC_WorkspaceSave(const char *project, const KC_Workspace *workspace);

void    KC_SettingsLoad(KC_Settings *settings);
bool    KC_SettingsSave(const KC_Settings *settings);

void    KC_CommandsLoad(const char *project, KC_Commands *commands);
bool    KC_CommandsCreateFile(const char *project, const KC_Commands *commands);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

uint64_t KC_Hash(const void *bytes, size_t size)
{
    const unsigned char *data = bytes;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < size; i++) {
        hash ^= data[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

// > PATHS
bool KC_ConfigPath(const char *name, char *out, size_t size)
{
    const char *xdg     = getenv("XDG_CONFIG_HOME");
    const char *home    = getenv("HOME");
    char directory[KC_PATH_MAX];
    if (xdg != NULL && xdg[0] == '/')           snprintf(directory, sizeof(directory), "%s/kairos-commander", xdg);
    else if (home != NULL && home[0] != '\0')   snprintf(directory, sizeof(directory), "%s/.config/kairos-commander", home);
    else return false;
    // Create the directory and the one for workspaces
    char parent[KC_PATH_MAX];
    snprintf(parent, sizeof(parent), "%s", directory);
    char *slash = strrchr(parent, '/');
    if (slash != NULL) { *slash = '\0'; mkdir(parent, 0700); }
    if (mkdir(directory, 0700) != 0 && errno != EEXIST) return false;
    char workspaces[KC_PATH_MAX + 16];
    snprintf(workspaces, sizeof(workspaces), "%s/workspaces", directory);
    mkdir(workspaces, 0700);
    return snprintf(out, size, "%s/%s", directory, name) < (int)size;
}

bool KC_NormalizeDirectory(const char *path, char *out, size_t size)
{
    char resolved[KC_PATH_MAX];
    struct stat info;
    if (path == NULL || path[0] == '\0') return false;
    if (path[0] == '~' && (path[1] == '/' || path[1] == '\0') && getenv("HOME") != NULL) {
        char expanded[KC_PATH_MAX];
        snprintf(expanded, sizeof(expanded), "%s%s", getenv("HOME"), path + 1);
        if (realpath(expanded, resolved) == NULL) return false;
    } else if (realpath(path, resolved) == NULL) {
        return false;
    }
    if (stat(resolved, &info) != 0 || !S_ISDIR(info.st_mode)) return false;
    if (strlen(resolved) + 1 > size) return false;
    memcpy(out, resolved, strlen(resolved) + 1);
    return true;
}

bool KC_PathInside(const char *root, const char *path)
{
    size_t length = strlen(root);
    if (strncmp(root, path, length) != 0) return false;
    return path[length] == '\0' || path[length] == '/';
}

const char *KC_Basename(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash != NULL && slash[1] != '\0' ? slash + 1 : path;
}
// < PATHS

// > INI
static char *KC_Trim(char *text)
{
    while (isspace((unsigned char)*text)) text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) end--;
    *end = '\0';
    return text;
}

bool KC_IniRead(const char *path, void (*entry)(const char *section, const char *key, const char *value, void *user), void *user)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) return false;
    // Lines as long as they are (a ship's messages): getline grows the buffer
    char *line = NULL, section[64] = "";
    size_t line_size = 0;
    while (getline(&line, &line_size, file) != -1) {
        char *text = KC_Trim(line);
        if (text[0] == '\0' || text[0] == '#' || text[0] == ';') continue;
        if (text[0] == '[') {
            char *close = strchr(text, ']');
            if (close != NULL) *close = '\0';
            snprintf(section, sizeof(section), "%s", KC_Trim(text + 1));
            continue;
        }
        char *equals = strchr(text, '=');
        if (equals == NULL) continue;
        *equals = '\0';
        entry(section, KC_Trim(text), KC_Trim(equals + 1), user);
    }
    free(line);
    fclose(file);
    return true;
}

bool KC_WriteFileAtomic(const char *path, const char *text)
{
    char temporary[KC_PATH_MAX + 32];
    snprintf(temporary, sizeof(temporary), "%s.%ld.tmp", path, (long)getpid());
    FILE *file = fopen(temporary, "w");
    if (file == NULL) return false;
    bool ok = fputs(text, file) >= 0;
    if (fclose(file) != 0) ok = false;
    if (ok) ok = rename(temporary, path) == 0;
    if (!ok) unlink(temporary);
    return ok;
}

// Appends to a growing text buffer (the files we write are small)
typedef struct {
    char    *text;
    size_t  length, capacity;
} KC_Text;

static void KC_TextAdd(KC_Text *out, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int needed = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (needed < 0) return;
    if (out->length + (size_t)needed + 1 > out->capacity) {
        size_t capacity = out->capacity ? out->capacity : 1024;
        while (capacity < out->length + (size_t)needed + 1) capacity *= 2;
        char *grown = realloc(out->text, capacity);
        if (grown == NULL) return;
        out->text = grown;
        out->capacity = capacity;
    }
    va_start(args, format);
    vsnprintf(out->text + out->length, (size_t)needed + 1, format, args);
    va_end(args);
    out->length += (size_t)needed;
}
// < INI

// > HISTORY
static void KC_HistoryEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_History *history = user;
    if (strcmp(section, "history") != 0) return;
    if (strcmp(key, "last") == 0) {
        snprintf(history->last, sizeof(history->last), "%s", value);
    } else if (strcmp(key, "recent") == 0 && history->count < KC_MAX_RECENTS) {
        KC_Recent *item = &history->items[history->count++];
        char path[KC_PATH_MAX];
        snprintf(path, sizeof(path), "%s", value);
        char *bar = strrchr(path, '|');
        if (bar != NULL) { *bar = '\0'; item->opened_at = strtoll(bar + 1, NULL, 10); }
        snprintf(item->path, sizeof(item->path), "%s", path);
    }
}

void KC_HistoryLoad(KC_History *history)
{
    char path[KC_PATH_MAX];
    memset(history, 0, sizeof(*history));
    if (KC_ConfigPath("history.ini", path, sizeof(path))) KC_IniRead(path, KC_HistoryEntry, history);
}

bool KC_HistorySave(const KC_History *history)
{
    char path[KC_PATH_MAX];
    if (!KC_ConfigPath("history.ini", path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "[history]\nlast = %s\n", history->last);
    for (int i = 0; i < history->count; i++)
        KC_TextAdd(&out, "recent = %s|%lld\n", history->items[i].path, (long long)history->items[i].opened_at);
    bool ok = out.text != NULL && KC_WriteFileAtomic(path, out.text);
    free(out.text);
    return ok;
}

// Moves the project to the front (adding it if new) and makes it the last one
void KC_HistoryAdd(KC_History *history, const char *path)
{
    int found = -1;
    for (int i = 0; i < history->count; i++)
        if (strcmp(history->items[i].path, path) == 0) found = i;
    if (found < 0) found = history->count < KC_MAX_RECENTS ? history->count++ : KC_MAX_RECENTS - 1;
    memmove(&history->items[1], &history->items[0], (size_t)found * sizeof(KC_Recent));
    snprintf(history->items[0].path, sizeof(history->items[0].path), "%s", path);
    history->items[0].opened_at = (int64_t)time(NULL);
    snprintf(history->last, sizeof(history->last), "%s", path);
}

void KC_HistoryRemove(KC_History *history, int index)
{
    if (index < 0 || index >= history->count) return;
    if (strcmp(history->last, history->items[index].path) == 0) history->last[0] = '\0';
    memmove(&history->items[index], &history->items[index + 1], (size_t)(history->count - index - 1) * sizeof(KC_Recent));
    history->count--;
}
// < HISTORY

// > WORKSPACE
static const char *KC_WIN_NAMES[EKC_Win_Count] = { "explorer", "editor", "terminal" };

void KC_WorkspaceDefault(KC_Workspace *workspace)
{
    memset(workspace, 0, sizeof(*workspace));
    workspace->explorer_width   = 0.22f;
    workspace->terminal_height  = 0.36f;
    // Floating over the cockpit: the project at the left, the editor and the
    // terminal at the right, one over the other
    workspace->windows[EKC_Win_Explorer]    = (KC_Placement){ false, 24, 40, 320, 620, EKC_Win_Explorer };
    workspace->windows[EKC_Win_Editor]      = (KC_Placement){ false, 356, 40, 920, 620, EKC_Win_Editor };
    workspace->windows[EKC_Win_Terminal]    = (KC_Placement){ false, 300, 160, 960, 560, EKC_Win_Terminal };
}

static void KC_WorkspaceEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_Workspace *workspace = user;
    if (strcmp(section, "files") == 0) {
        if (strcmp(key, "selected") == 0) workspace->selected = atoi(value);
        if (strcmp(key, "file") == 0 && workspace->file_count < KC_MAX_OPEN_FILES) {
            int index = workspace->file_count++;
            char path[KC_PATH_MAX];
            snprintf(path, sizeof(path), "%s", value);
            char *bar = strrchr(path, '|');
            if (bar != NULL) { *bar = '\0'; workspace->file_lines[index] = atoi(bar + 1); }
            snprintf(workspace->files[index], KC_PATH_MAX, "%s", path);
        }
    } else if (strcmp(section, "layout") == 0) {
        float number = strtof(value, NULL);
        if (strcmp(key, "explorer_width") == 0 && number > 0.05f && number < 0.8f) workspace->explorer_width = number;
        if (strcmp(key, "terminal_height") == 0 && number > 0.05f && number < 0.9f) workspace->terminal_height = number;
    } else if (strcmp(section, "explorer") == 0) {
        if (strcmp(key, "expanded") == 0 && workspace->expanded_count < 64)
            snprintf(workspace->expanded[workspace->expanded_count++], KC_PATH_MAX, "%s", value);
    } else {
        for (int i = 0; i < EKC_Win_Count; i++) {
            char name[32];
            snprintf(name, sizeof(name), "window.%s", KC_WIN_NAMES[i]);
            if (strcmp(section, name) != 0) continue;
            KC_Placement *window = &workspace->windows[i];
            if (strcmp(key, "docked") == 0) window->docked = atoi(value) != 0;
            if (strcmp(key, "x") == 0)      window->x = strtof(value, NULL);
            if (strcmp(key, "y") == 0)      window->y = strtof(value, NULL);
            if (strcmp(key, "width") == 0)  window->width = strtof(value, NULL);
            if (strcmp(key, "height") == 0) window->height = strtof(value, NULL);
            if (strcmp(key, "slot") == 0 && atoi(value) >= 0 && atoi(value) < 4) window->slot = atoi(value);
        }
    }
}

static bool KC_WorkspacePath(const char *project, char *out, size_t size)
{
    char name[64];
    snprintf(name, sizeof(name), "workspaces/%016llx.ini", (unsigned long long)KC_Hash(project, strlen(project)));
    return KC_ConfigPath(name, out, size);
}

void KC_WorkspaceLoad(const char *project, KC_Workspace *workspace)
{
    char path[KC_PATH_MAX];
    KC_WorkspaceDefault(workspace);
    if (KC_WorkspacePath(project, path, sizeof(path))) KC_IniRead(path, KC_WorkspaceEntry, workspace);
}

bool KC_WorkspaceSave(const char *project, const KC_Workspace *workspace)
{
    char path[KC_PATH_MAX];
    if (!KC_WorkspacePath(project, path, sizeof(path))) return false;
    KC_Text out = { 0 };
    KC_TextAdd(&out, "# Kairos Commander workspace of %s\n[project]\npath = %s\n\n[files]\nselected = %d\n",
        project, project, workspace->selected);
    for (int i = 0; i < workspace->file_count; i++)
        KC_TextAdd(&out, "file = %s|%d\n", workspace->files[i], workspace->file_lines[i]);
    KC_TextAdd(&out, "\n[layout]\nexplorer_width = %.3f\nterminal_height = %.3f\n",
        workspace->explorer_width, workspace->terminal_height);
    for (int i = 0; i < EKC_Win_Count; i++) {
        const KC_Placement *window = &workspace->windows[i];
        KC_TextAdd(&out, "\n[window.%s]\ndocked = %d\nslot = %d\nx = %.0f\ny = %.0f\nwidth = %.0f\nheight = %.0f\n",
            KC_WIN_NAMES[i], window->docked, window->slot, window->x, window->y, window->width, window->height);
    }
    KC_TextAdd(&out, "\n[explorer]\n");
    for (int i = 0; i < workspace->expanded_count; i++)
        KC_TextAdd(&out, "expanded = %s\n", workspace->expanded[i]);
    bool ok = out.text != NULL && KC_WriteFileAtomic(path, out.text);
    free(out.text);
    return ok;
}
// < WORKSPACE

// > SETTINGS
static void KC_SettingsEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_Settings *settings = user;
    if (strcmp(section, "window") == 0) {
        if (strcmp(key, "width") == 0)      settings->width = atoi(value);
        if (strcmp(key, "height") == 0)     settings->height = atoi(value);
        if (strcmp(key, "x") == 0)          settings->x = atoi(value);
        if (strcmp(key, "y") == 0)          settings->y = atoi(value);
        if (strcmp(key, "maximized") == 0)  settings->maximized = atoi(value) != 0;
        if (strcmp(key, "fullscreen") == 0) settings->fullscreen = atoi(value) != 0;
        if (strcmp(key, "keep_focus") == 0) settings->keep_focus = atoi(value) != 0;
    } else if (strcmp(section, "text") == 0 && strcmp(key, "scale") == 0) {
        settings->font_scale = (float)atof(value);
    } else if (strcmp(section, "text") == 0 && strcmp(key, "font") == 0) {
        settings->pixel_font = strcmp(value, "pixel") == 0;
    } else if (strcmp(section, "text") == 0 && strcmp(key, "gui_font") == 0) {
        settings->gui_unifont = strcmp(value, "unifont") == 0;
    } else if (strcmp(section, "clock") == 0 && strcmp(key, "24h") == 0) {
        settings->clock_24h = atoi(value) != 0;
    } else if (strcmp(section, "sound") == 0 && strcmp(key, "music") == 0) {
        snprintf(settings->music, sizeof(settings->music), "%s", value);
    } else if (strcmp(section, "sound") == 0 && strcmp(key, "volume") == 0) {
        settings->music_volume = strtof(value, NULL);
    } else if (strcmp(section, "sound") == 0 && strcmp(key, "on") == 0) {
        settings->music_on = atoi(value) != 0;
    } else if (strcmp(section, "steam_deck") == 0) {
        if (strcmp(key, "mode") == 0)               settings->deck_mode = atoi(value) != 0;
        if (strcmp(key, "keyboard_opacity") == 0)   settings->keyboard_opacity = strtof(value, NULL);
    } else if (strcmp(section, "desk") == 0 && strcmp(key, "wallpaper") == 0) {
        settings->land = strcmp(value, "voronoi") != 0;
    } else if (strcmp(section, "plan") == 0 && strcmp(key, "wake_after_limit") == 0) {
        settings->wake_after_limit = atoi(value) != 0;
    } else if (strcmp(section, "commander") == 0) {
        if (strcmp(key, "renew_at") == 0)       settings->renew_at = atoi(value);
        if (strcmp(key, "renew_cold_at") == 0)  settings->renew_cold_at = atoi(value);
    } else if (strcmp(section, "space") == 0) {
        if (strcmp(key, "ship_speed") == 0)     settings->ship_speed = strtof(value, NULL);
        if (strcmp(key, "whole_scale") == 0)    settings->whole_scale = atoi(value) != 0;
        if (strcmp(key, "side_width") == 0)     settings->side_width = strtof(value, NULL);
        if (strcmp(key, "orbit_height") == 0)   settings->orbit_height = strtof(value, NULL);
        if (strcmp(key, "agents_split") == 0)   settings->agents_split = strtof(value, NULL);
        if (strcmp(key, "cockpit_art") == 0)
            settings->cockpit_art = strcmp(value, "art") == 0;
    }
}

void KC_SettingsLoad(KC_Settings *settings)
{
    char path[KC_PATH_MAX];
    *settings = (KC_Settings){ .width = 1440, .height = 900, .x = -1, .y = -1, .maximized = true, .fullscreen = true, .keep_focus = true,
                               .font_scale = 1, .pixel_font = false, .music_volume = 0.5f, .music_on = true,
                               .ship_speed = 1, .side_width = KC_SIDE_WIDTH, .orbit_height = KC_ORBIT_HEIGHT, .agents_split = KC_AGENTS_SPLIT,
                               .renew_at = KC_RENEW_AT, .renew_cold_at = KC_RENEW_COLD_AT, .deck_mode = false, .keyboard_opacity = 0.75f, .land = true };
    if (KC_ConfigPath("settings.ini", path, sizeof(path))) KC_IniRead(path, KC_SettingsEntry, settings);
    if (settings->width < 640)  settings->width = 640;
    if (settings->height < 400) settings->height = 400;
    if (!(settings->font_scale >= 1 && settings->font_scale <= 4)) settings->font_scale = 1;
    if (!(settings->music_volume >= 0 && settings->music_volume <= 1)) settings->music_volume = 0.5f;
    if (!(settings->ship_speed >= 0 && settings->ship_speed <= 20)) settings->ship_speed = 1;
    if (settings->renew_at < 0) settings->renew_at = KC_RENEW_AT;
    if (settings->renew_cold_at < 0) settings->renew_cold_at = KC_RENEW_COLD_AT;
    if (!(settings->side_width >= 0.1f && settings->side_width <= 0.6f))        settings->side_width = KC_SIDE_WIDTH;
    if (!(settings->orbit_height >= 0.1f && settings->orbit_height <= 0.9f))    settings->orbit_height = KC_ORBIT_HEIGHT;
    if (!(settings->agents_split >= 0.1f && settings->agents_split <= 0.9f))    settings->agents_split = KC_AGENTS_SPLIT;
    if (!(settings->keyboard_opacity >= 0.3f && settings->keyboard_opacity <= 1)) settings->keyboard_opacity = 0.75f;
}

bool KC_SettingsSave(const KC_Settings *settings)
{
    char path[KC_PATH_MAX], text[KC_PATH_MAX + 3584];
    if (!KC_ConfigPath("settings.ini", path, sizeof(path))) return false;
    snprintf(text, sizeof(text),
        "# keep_focus: 1 takes the focus back from windows that open over the fullscreen (not after Alt+Tab)\n"
        "[window]\nwidth = %d\nheight = %d\nx = %d\ny = %d\nmaximized = %d\nfullscreen = %d\nkeep_focus = %d\n\n"
        "# Editor and terminal text: 1 = 16 px cells, 1.5 = 24 px, 2 = 32 px, 3, 4\n"
        "# font: pixel (raylib's) or unifont, in the terminals, the explorer and the monitors\n"
        "# gui_font: sharetech or unifont, the windows' titles, buttons and menus\n"
        "[text]\nscale = %g\nfont = %s\ngui_font = %s\n\n"
        "# 24h: 1 for 17:05, 0 for 5:05 PM; a click on the clock's AM/PM changes it\n"
        "[clock]\n24h = %d\n\n"
        "# Background music, repeating (mp3, ogg, wav, flac, xm, mod); empty: the first file\n"
        "# of assets/music, or Broky's Drift Over D. volume from 0 (silence) to 1\n"
        "# on: 0 keeps it silent (M and Options > Music change it)\n"
        "[sound]\nmusic = %s\nvolume = %.2f\non = %d\n\n"
        "# ship_speed: how fast a ship that waits for you bobs (1 default, 0 still)\n"
        "# cockpit_art: how a cockpit opens: compact (ImKairos controls only) or art; its View\n"
        "# button changes it\n"
        "# whole_scale: 1 draws the art only at whole factors (pixel-exact, with borders)\n"
        "# The columns (fractions, kept as the edges are dragged): side_width of the right\n"
        "# column (orbit over project), orbit_height of it, agents_split between the cockpits\n"
        "[space]\nship_speed = %.2f\ncockpit_art = %s\nwhole_scale = %d\nside_width = %.3f\norbit_height = %.3f\nagents_split = %.3f\n\n"
        "# renew_at: thousands of tokens of context from which a commander is relieved: the next\n"
        "# instruction goes to a new one, the old one to the hangar (0 never)\n"
        "# renew_cold_at: the same when it has not answered for an hour: its context is not cached\n"
        "# any more and would be paid whole (0: only renew_at counts)\n"
        "[commander]\nrenew_at = %d\nrenew_cold_at = %d\n\n"
        "# wake_after_limit: 1 tells the ships whose turn the plan's limit stopped to go on\n"
        "# when it resets (as Claude Code's status line says), 0 leaves them waiting for you\n"
        "[plan]\nwake_after_limit = %d\n\n"
        "# wallpaper: land (the animated landscape) or voronoi (the plates); Options > Wallpaper\n"
        "[desk]\nwallpaper = %s\n\n"
        "# mode: 1 shows a keyboard on the screen while a text field, the editor or a terminal\n"
        "# is written; keyboard_opacity from 0.3 to 1\n"
        "[steam_deck]\nmode = %d\nkeyboard_opacity = %.2f\n",
        settings->width, settings->height, settings->x, settings->y, settings->maximized,
        settings->fullscreen, settings->keep_focus, settings->font_scale,
        settings->pixel_font ? "pixel" : "unifont", settings->gui_unifont ? "unifont" : "sharetech", settings->clock_24h, settings->music, settings->music_volume, settings->music_on,
        settings->ship_speed, settings->cockpit_art ? "art" : "compact",
        settings->whole_scale, settings->side_width, settings->orbit_height, settings->agents_split,
        settings->renew_at, settings->renew_cold_at, settings->wake_after_limit, settings->land ? "land" : "voronoi", settings->deck_mode, settings->keyboard_opacity);
    return KC_WriteFileAtomic(path, text);
}
// < SETTINGS

// > COMMANDS
static void KC_CommandsEntry(const char *section, const char *key, const char *value, void *user)
{
    KC_Commands *commands = user;
    if (strcmp(section, "commands") != 0) return;
    char *target = NULL;
    if (strcmp(key, "build") == 0)  target = commands->build;
    if (strcmp(key, "run") == 0)    target = commands->run;
    if (strcmp(key, "test") == 0)   target = commands->test;
    if (strcmp(key, "clean") == 0)  target = commands->clean;
    if (target != NULL) snprintf(target, KC_COMMAND_MAX, "%s", value);
}

static bool KC_ProjectHas(const char *project, const char *name)
{
    char path[KC_PATH_MAX + 64];
    snprintf(path, sizeof(path), "%s/%s", project, name);
    return access(path, F_OK) == 0;
}

// Commands from .kairos-commander.ini; without it, guessed from the build
// files the project has. A command the file leaves out stays guessed.
void KC_CommandsLoad(const char *project, KC_Commands *commands)
{
    memset(commands, 0, sizeof(*commands));
    if (KC_ProjectHas(project, "run/build-linux.sh")) {
        snprintf(commands->build, KC_COMMAND_MAX, "sh run/build-linux.sh");
        if (KC_ProjectHas(project, "run/run-linux.sh"))  snprintf(commands->run, KC_COMMAND_MAX, "sh run/run-linux.sh");
        if (KC_ProjectHas(project, "run/test-linux.sh")) snprintf(commands->test, KC_COMMAND_MAX, "sh run/test-linux.sh");
    } else if (KC_ProjectHas(project, "Makefile") || KC_ProjectHas(project, "makefile")) {
        snprintf(commands->build, KC_COMMAND_MAX, "make");
        snprintf(commands->run, KC_COMMAND_MAX, "make run");
        snprintf(commands->test, KC_COMMAND_MAX, "make test");
        snprintf(commands->clean, KC_COMMAND_MAX, "make clean");
    } else if (KC_ProjectHas(project, "CMakeLists.txt")) {
        snprintf(commands->build, KC_COMMAND_MAX, "cmake -S . -B build && cmake --build build");
        snprintf(commands->test, KC_COMMAND_MAX, "ctest --test-dir build");
        snprintf(commands->clean, KC_COMMAND_MAX, "cmake --build build --target clean");
    } else if (KC_ProjectHas(project, "Cargo.toml")) {
        snprintf(commands->build, KC_COMMAND_MAX, "cargo build");
        snprintf(commands->run, KC_COMMAND_MAX, "cargo run");
        snprintf(commands->test, KC_COMMAND_MAX, "cargo test");
        snprintf(commands->clean, KC_COMMAND_MAX, "cargo clean");
    } else if (KC_ProjectHas(project, "package.json")) {
        snprintf(commands->build, KC_COMMAND_MAX, "npm run build --if-present");
        snprintf(commands->run, KC_COMMAND_MAX, "npm start");
        snprintf(commands->test, KC_COMMAND_MAX, "npm test");
    }
    char path[KC_PATH_MAX + 64];
    snprintf(path, sizeof(path), "%s/%s", project, KC_PROJECT_INI);
    commands->from_file = KC_IniRead(path, KC_CommandsEntry, commands);
}

// Writes .kairos-commander.ini with the current commands, only if missing
bool KC_CommandsCreateFile(const char *project, const KC_Commands *commands)
{
    char path[KC_PATH_MAX + 64], text[4 * KC_COMMAND_MAX + 256];
    snprintf(path, sizeof(path), "%s/%s", project, KC_PROJECT_INI);
    if (access(path, F_OK) == 0) return true;
    snprintf(text, sizeof(text),
        "# Kairos Commander project commands, run from the project directory\n"
        "[commands]\nbuild = %s\nrun = %s\ntest = %s\nclean = %s\n",
        commands->build, commands->run, commands->test, commands->clean);
    return KC_WriteFileAtomic(path, text);
}
// < COMMANDS
#endif
// < MODULE: PROJECT
