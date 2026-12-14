#pragma once
// > MODULE: APP
// The state of the IDE and the actions the windows and the toolbar call:
// open a project, open and save files, run commands, start terminals.
// Nothing here draws.
//
// Unsaved text survives closing the IDE, switching projects or a crash: every
// few seconds it is kept in $XDG_CONFIG_HOME/kairos-commander/unsaved, and
// restored, still unsaved, the next time the file opens. The copy goes away
// when the document is saved, reloaded clean or its changes are discarded.
#ifndef IDE_SYNTAX_HL
 #include "global.h"     // Only for the editor: main.c includes ImKairos first
 #include "gui.h"
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "_explorer.h"
#include "_terminal.h"

#define KC_MAX_DOCS         KC_MAX_OPEN_FILES
#define KC_MAX_TERMS        8
#define KC_WIN_ID(win)      ((win) + 1)         // ImKairos window id of an EKC_Win
#define KC_LAUNCHER_ID      10
#define KC_ABOUT_ID         11
#define KC_DISK_POLL_S      0.5
#define KC_SCAN_S           1.0
#define KC_KEEP_S           2.0

typedef enum {
    EKC_Cmd_Build,
    EKC_Cmd_Run,
    EKC_Cmd_Test,
    EKC_Cmd_Clean,
    EKC_Cmd_Count
} EKC_Cmd;

typedef enum {
    EKC_Prompt_None,
    EKC_Prompt_NewFile,
    EKC_Prompt_NewDir,
    EKC_Prompt_Rename,
    EKC_Prompt_Delete,
    EKC_Prompt_CloseDoc,        // Close a document with unsaved changes
} EKC_Prompt;

typedef enum {
    EKC_Drag_None,
    EKC_Drag_Text,
    EKC_Drag_VBar,
    EKC_Drag_HBar,
    EKC_Drag_SplitX,
    EKC_Drag_SplitY,
} EKC_Drag;

// Monospaced text for the editor and the terminals: Unifont, drawn in cells
typedef struct {
    Font            font;
    int16_t         *glyph;         // Glyph index of each BMP codepoint, -1 if none
    int             fallback;
    int             scale;
    float           cw, ch;         // Cell size in pixels
} KC_Mono;

typedef struct {
    // Project
    bool            project_open;
    char            project[KC_PATH_MAX];
    char            launch_dir[KC_PATH_MAX];
    KC_History      history;
    KC_Workspace    workspace;
    KC_Settings     settings;
    KC_Commands     commands;
    KC_Explorer     explorer;
    char            explorer_selected[KC_PATH_MAX];
    float           explorer_scroll;
    bool            explorer_reveal;    // Scroll to the selected row
    double          next_scan;
    // Prompt shown in the explorer (or the editor, to close a document)
    EKC_Prompt      prompt;
    char            prompt_path[KC_PATH_MAX];
    char            prompt_text[KC_NAME_MAX];
    bool            prompt_focus;
    int             prompt_doc;
    // Launcher
    char            launcher_path[KC_PATH_MAX];
    char            browse_dir[KC_PATH_MAX];
    float           browse_scroll;
    // Documents
    KC_Document     docs[KC_MAX_DOCS];
    int             doc_count;
    int             doc_selected;
    char            doc_labels[KC_MAX_DOCS][96];
    GUI_Tab         doc_tabs[KC_MAX_DOCS];
    GUI_Tabs        doc_strip;
    int             doc_max_columns[KC_MAX_DOCS];
    uint64_t        doc_max_version[KC_MAX_DOCS];
    double          next_disk_poll;
    uint64_t        doc_kept[KC_MAX_DOCS];      // Version kept in unsaved/, 0 if none
    double          next_keep;
    // Editor view
    bool            editor_focus_request;
    bool            editor_ensure_visible;
    double          editor_blink;
    bool            find_open;
    bool            find_focus_request;
    bool            find_case;
    char            find_text[256];
    // Terminals
    KC_Terminal     terms[KC_MAX_TERMS];
    bool            term_used[KC_MAX_TERMS];
    int             term_count;             // Used slots, in tab order: term_order[]
    int             term_order[KC_MAX_TERMS];
    int             term_selected;          // Index in term_order
    char            term_labels[KC_MAX_TERMS][64];
    GUI_Tab         term_tabs[KC_MAX_TERMS];
    GUI_Tabs        term_strip;
    int             term_view[KC_MAX_TERMS];        // Lines scrolled back, 0 = following
    int             term_sb_seen[KC_MAX_TERMS];
    bool            term_focus_request;
    bool            term_selecting;
    bool            term_has_selection;
    int             term_sel_row0, term_sel_col0, term_sel_row1, term_sel_col1;
    // Project commands
    int             command_term[EKC_Cmd_Count];    // Slot of the terminal running it, -1 if none
    EKC_Cmd         last_command;
    bool            command_active;                 // A command ran (status bar shows it)
    double          command_started, command_ended;
    // Layout
    EKC_Drag        drag;
    float           drag_offset;
    int             moving_window;                  // Floating main window being moved (id), 0 if none
    Rectangle       limits;
    // Where the tree, the editor text and the terminal screen were drawn
    Rectangle       shape_tree, shape_text, shape_screen;
    // Text, status
    KC_Mono         mono;
    char            status[512];
    bool            status_error;
    double          status_time;
    Texture2D       splash;
    double          started;
    double          last_activity;
    bool            quit;
} KC_App;

static KC_App APP;

#define KC_EDITOR_FOCUS     ((void *)&APP.docs)
#define KC_TERMINAL_FOCUS   ((void *)&APP.terms)

// > INDEX
void    KC_AppInit(void);
void    KC_AppStatus(bool error, const char *format, ...);
bool    KC_AppOpenProject(const char *path);
void    KC_AppCloseProject(void);
bool    KC_AppOpenFile(const char *path, int line);
void    KC_AppSelectDoc(int index);
void    KC_AppCloseDoc(int index);
bool    KC_AppSaveDoc(int index);
void    KC_AppSaveAll(void);
int     KC_AppDirtyCount(void);
int     KC_AppFindDoc(const char *path);
void    KC_AppRunCommand(EKC_Cmd command);
void    KC_AppStop(void);
int     KC_AppNewTerminal(const char *title, char *const argv[]);
void    KC_AppCloseTerminal(int order_index);
KC_Terminal *KC_AppSelectedTerminal(void);
void    KC_AppPoll(double now);
void    KC_AppCaptureWorkspace(void);
void    KC_AppShowWindow(EKC_Win win);
const char *KC_CommandName(EKC_Cmd command);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

const char *KC_CommandName(EKC_Cmd command)
{
    static const char *names[EKC_Cmd_Count] = { "build", "run", "test", "clean" };
    return names[command];
}

static const char *KC_CommandText(EKC_Cmd command)
{
    switch (command) {
    case EKC_Cmd_Build: return APP.commands.build;
    case EKC_Cmd_Run:   return APP.commands.run;
    case EKC_Cmd_Test:  return APP.commands.test;
    default:            return APP.commands.clean;
    }
}

void KC_AppStatus(bool error, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(APP.status, sizeof(APP.status), format, args);
    va_end(args);
    APP.status_error    = error;
    APP.status_time     = GetTime();
}

void KC_AppInit(void)
{
    APP.doc_selected    = -1;
    APP.term_selected   = -1;
    APP.doc_strip       = (GUI_Tabs){ .selected = &APP.doc_selected, .tabs = APP.doc_tabs, .clicked = -1, .right_clicked = -1 };
    APP.term_strip      = (GUI_Tabs){ .selected = &APP.term_selected, .tabs = APP.term_tabs, .clicked = -1, .right_clicked = -1 };
    for (int i = 0; i < EKC_Cmd_Count; i++) APP.command_term[i] = -1;
    KC_SettingsLoad(&APP.settings);
    KC_HistoryLoad(&APP.history);
    KC_WorkspaceDefault(&APP.workspace);
}

// > UNSAVED TEXT
static bool KC_AppUnsavedPath(const char *file, char *out, size_t size)
{
    char directory[KC_PATH_MAX], name[64];
    if (!KC_ConfigPath("unsaved", directory, sizeof(directory))) return false;
    mkdir(directory, 0700);
    snprintf(name, sizeof(name), "unsaved/%016llx.txt", (unsigned long long)KC_Hash(file, strlen(file)));
    return KC_ConfigPath(name, out, size);
}

static void KC_AppKeepUnsaved(const KC_Document *doc)
{
    char path[KC_PATH_MAX];
    if (!KC_AppUnsavedPath(doc->path, path, sizeof(path))) return;
    FILE *file = fopen(path, "wb");
    if (file == NULL) return;
    fwrite(doc->text, 1, doc->length, file);
    fclose(file);
}

// Puts back the unsaved text kept for this file, if any, as an undoable edit
static void KC_AppRestoreUnsaved(KC_Document *doc)
{
    char path[KC_PATH_MAX];
    if (!KC_AppUnsavedPath(doc->path, path, sizeof(path))) return;
    FILE *file = fopen(path, "rb");
    if (file == NULL) return;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (text != NULL && fread(text, 1, (size_t)size, file) == (size_t)size) {
        size_t cursor = doc->cursor;
        KC_DocReplace(doc, 0, doc->length, text, (size_t)size, 0);
        KC_DocSetCursor(doc, cursor, false);
    }
    free(text);
    fclose(file);
}

static void KC_AppForgetUnsaved(const char *file)
{
    char path[KC_PATH_MAX];
    if (KC_AppUnsavedPath(file, path, sizeof(path))) unlink(path);
}

// Keeps a copy of every document with unsaved changes; forgets the copies of
// the ones that are clean again
static void KC_AppKeepAll(void)
{
    for (int i = 0; i < APP.doc_count; i++) {
        KC_Document *doc = &APP.docs[i];
        if (doc->dirty && APP.doc_kept[i] != doc->version) {
            KC_AppKeepUnsaved(doc);
            APP.doc_kept[i] = doc->version;
        } else if (!doc->dirty && APP.doc_kept[i] != 0) {
            KC_AppForgetUnsaved(doc->path);
            APP.doc_kept[i] = 0;
        }
    }
}
// < UNSAVED TEXT

// > DOCUMENTS
int KC_AppFindDoc(const char *path)
{
    for (int i = 0; i < APP.doc_count; i++)
        if (strcmp(APP.docs[i].path, path) == 0) return i;
    return -1;
}

void KC_AppSelectDoc(int index)
{
    if (index < 0 || index >= APP.doc_count) return;
    APP.doc_selected = index;
    snprintf(APP.explorer_selected, sizeof(APP.explorer_selected), "%s", APP.docs[index].path);
    KC_ExplorerReveal(&APP.explorer, APP.docs[index].path);
    APP.explorer_reveal = true;
    APP.next_scan       = 0;
}

bool KC_AppOpenFile(const char *path, int line)
{
    char error[128];
    int index = KC_AppFindDoc(path);
    if (index < 0) {
        if (APP.doc_count == KC_MAX_DOCS) {
            KC_AppStatus(true, "Too many open files: close one first");
            return false;
        }
        index = APP.doc_count;
        if (!KC_DocOpen(&APP.docs[index], path, error, sizeof(error))) {
            KC_AppStatus(true, "Cannot open %s: %s", KC_Basename(path), error);
            return false;
        }
        APP.doc_count++;
        APP.doc_max_version[index] = 0;
        APP.doc_kept[index] = 0;
        KC_AppRestoreUnsaved(&APP.docs[index]);
        if (APP.docs[index].dirty) APP.doc_kept[index] = APP.docs[index].version;
        if (line > 0) KC_DocSetCursor(&APP.docs[index], KC_DocLineStart(&APP.docs[index], line), false);
    }
    KC_AppSelectDoc(index);
    APP.editor_focus_request    = true;
    APP.editor_ensure_visible   = true;
    KC_AppShowWindow(EKC_Win_Editor);
    return true;
}

void KC_AppCloseDoc(int index)
{
    if (index < 0 || index >= APP.doc_count) return;
    KC_AppForgetUnsaved(APP.docs[index].path);
    KC_DocClose(&APP.docs[index]);
    memmove(&APP.doc_kept[index], &APP.doc_kept[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(uint64_t));
    memmove(&APP.docs[index], &APP.docs[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(KC_Document));
    memmove(&APP.doc_max_version[index], &APP.doc_max_version[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(uint64_t));
    memmove(&APP.doc_max_columns[index], &APP.doc_max_columns[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(int));
    APP.doc_count--;
    memset(&APP.docs[APP.doc_count], 0, sizeof(KC_Document));
    if (APP.doc_selected >= APP.doc_count) APP.doc_selected = APP.doc_count - 1;
    else if (APP.doc_selected > index) APP.doc_selected--;
    if (APP.doc_selected >= 0) KC_AppSelectDoc(APP.doc_selected);
}

bool KC_AppSaveDoc(int index)
{
    char error[128];
    if (index < 0 || index >= APP.doc_count) return false;
    KC_Document *doc = &APP.docs[index];
    if (doc->conflict) {
        KC_AppStatus(true, "%s changed on disk: choose Reload or Keep mine first", KC_Basename(doc->path));
        return false;
    }
    if (!KC_DocSave(doc, error, sizeof(error))) {
        KC_AppStatus(true, "Cannot save %s: %s", KC_Basename(doc->path), error);
        return false;
    }
    KC_AppStatus(false, "Saved %s", KC_Basename(doc->path));
    return true;
}

void KC_AppSaveAll(void)
{
    int saved = 0, failed = 0;
    for (int i = 0; i < APP.doc_count; i++) {
        if (!APP.docs[i].dirty && !APP.docs[i].missing) continue;
        if (KC_AppSaveDoc(i)) saved++;
        else failed++;
    }
    if (failed == 0) KC_AppStatus(false, "Saved %d file%s", saved, saved == 1 ? "" : "s");
}

int KC_AppDirtyCount(void)
{
    int dirty = 0;
    for (int i = 0; i < APP.doc_count; i++) dirty += APP.docs[i].dirty;
    return dirty;
}
// < DOCUMENTS

// > TERMINALS
KC_Terminal *KC_AppSelectedTerminal(void)
{
    if (APP.term_selected < 0 || APP.term_selected >= APP.term_count) return NULL;
    return &APP.terms[APP.term_order[APP.term_selected]];
}

static int KC_AppTermSlot(void)
{
    for (int i = 0; i < KC_MAX_TERMS; i++)
        if (!APP.term_used[i]) return i;
    return -1;
}

static void KC_AppSelectTermSlot(int slot)
{
    for (int i = 0; i < APP.term_count; i++)
        if (APP.term_order[i] == slot) APP.term_selected = i;
    APP.term_focus_request  = true;
    APP.term_has_selection  = false;
    KC_AppShowWindow(EKC_Win_Terminal);
}

// Starts a process in a new terminal tab, in the project directory; returns
// its slot or -1
int KC_AppNewTerminal(const char *title, char *const argv[])
{
    if (!APP.project_open) return -1;
    int slot = KC_AppTermSlot();
    if (slot < 0) {
        KC_AppStatus(true, "All %d terminals are in use: close one", KC_MAX_TERMS);
        return -1;
    }
    KC_Terminal *term = &APP.terms[slot];
    if (!KC_TermInit(term, 24, 80)) return -1;
    bool started = argv != NULL ? KC_TermSpawn(term, title, APP.project, argv) : KC_TermSpawnShell(term, APP.project);
    if (!started) {
        KC_TermClose(term);
        KC_AppStatus(true, "Cannot start %s", title);
        return -1;
    }
    APP.term_used[slot]     = true;
    APP.term_view[slot]     = 0;
    APP.term_sb_seen[slot]  = 0;
    APP.term_order[APP.term_count++] = slot;
    KC_AppSelectTermSlot(slot);
    return slot;
}

void KC_AppCloseTerminal(int order_index)
{
    if (order_index < 0 || order_index >= APP.term_count) return;
    int slot = APP.term_order[order_index];
    KC_TermClose(&APP.terms[slot]);
    APP.term_used[slot] = false;
    for (int i = 0; i < EKC_Cmd_Count; i++)
        if (APP.command_term[i] == slot) APP.command_term[i] = -1;
    memmove(&APP.term_order[order_index], &APP.term_order[order_index + 1], (size_t)(APP.term_count - order_index - 1) * sizeof(int));
    APP.term_count--;
    if (APP.term_selected >= APP.term_count) APP.term_selected = APP.term_count - 1;
    APP.term_has_selection = false;
}

// Build, run, test or clean, in its own terminal tab (reused next time).
// Unsaved files are saved first.
void KC_AppRunCommand(EKC_Cmd command)
{
    const char *text = KC_CommandText(command);
    const char *name = KC_CommandName(command);
    if (!APP.project_open) return;
    if (text[0] == '\0') {
        KC_AppStatus(true, "No %s command: add it to %s (Commands button)", name, KC_PROJECT_INI);
        return;
    }
    int slot = APP.command_term[command];
    if (slot >= 0 && APP.terms[slot].running) {
        KC_AppSelectTermSlot(slot);
        KC_AppStatus(true, "%s is still running: Stop it first", name);
        return;
    }
    KC_AppSaveAll();
    if (slot >= 0) {
        // Same tab, fresh screen
        KC_TermClose(&APP.terms[slot]);
        KC_TermInit(&APP.terms[slot], 24, 80);
        APP.term_view[slot] = 0;
        APP.term_sb_seen[slot] = 0;
        if (!KC_TermSpawnCommand(&APP.terms[slot], name, APP.project, text)) {
            KC_AppStatus(true, "Cannot start %s", name);
            return;
        }
        KC_AppSelectTermSlot(slot);
    } else {
        char *argv[] = { "/bin/sh", "-c", (char *)text, NULL };
        slot = KC_AppNewTerminal(name, argv);
        if (slot < 0) return;
        APP.command_term[command] = slot;
    }
    char banner[KC_COMMAND_MAX + 64];
    snprintf(banner, sizeof(banner), "\033[7m %s \033[0m %s\r\n", name, text);
    KC_TermEcho(&APP.terms[slot], banner);
    APP.last_command    = command;
    APP.command_active  = true;
    APP.command_started = GetTime();
    APP.command_ended   = 0;
    KC_AppStatus(false, "Running %s: %s", name, text);
}

// Stops the last command if it runs, otherwise the selected terminal
void KC_AppStop(void)
{
    int slot = APP.command_active ? APP.command_term[APP.last_command] : -1;
    KC_Terminal *term = slot >= 0 && APP.terms[slot].running ? &APP.terms[slot] : KC_AppSelectedTerminal();
    if (term == NULL || !term->running) {
        KC_AppStatus(false, "Nothing is running");
        return;
    }
    KC_TermStop(term, GetTime());
    KC_AppStatus(false, "Stopping %s...", term->title);
}
// < TERMINALS

// > WINDOWS
void KC_AppShowWindow(EKC_Win win)
{
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    if (window == NULL) return;
    if (window->minimized) GUI_RestoreWindow(window->id);
}
// < WINDOWS

// > PROJECT
void KC_AppCaptureWorkspace(void)
{
    KC_Workspace *workspace = &APP.workspace;
    workspace->file_count = 0;
    for (int i = 0; i < APP.doc_count && i < KC_MAX_OPEN_FILES; i++) {
        snprintf(workspace->files[i], KC_PATH_MAX, "%s", APP.docs[i].path);
        workspace->file_lines[i] = KC_DocLineOf(&APP.docs[i], APP.docs[i].cursor);
        workspace->file_count++;
    }
    workspace->selected = APP.doc_selected;
    workspace->expanded_count = 0;
    for (int i = 0; i < APP.explorer.open_count && i < 64; i++)
        snprintf(workspace->expanded[workspace->expanded_count++], KC_PATH_MAX, "%s", APP.explorer.open[i]);
}

void KC_AppCloseProject(void)
{
    if (!APP.project_open) return;
    KC_AppCaptureWorkspace();
    KC_WorkspaceSave(APP.project, &APP.workspace);
    for (int i = 0; i < APP.doc_count; i++) {
        if (APP.docs[i].dirty) KC_AppKeepUnsaved(&APP.docs[i]);
        else if (APP.doc_kept[i] != 0) KC_AppForgetUnsaved(APP.docs[i].path);
        APP.doc_kept[i] = 0;
        KC_DocClose(&APP.docs[i]);
    }
    APP.doc_count       = 0;
    APP.doc_selected    = -1;
    while (APP.term_count > 0) KC_AppCloseTerminal(APP.term_count - 1);
    KC_ExplorerFree(&APP.explorer);
    APP.project_open    = false;
    APP.project[0]      = '\0';
    APP.prompt          = EKC_Prompt_None;
    APP.command_active  = false;
}

bool KC_AppOpenProject(const char *path)
{
    char directory[KC_PATH_MAX];
    char expanded[KC_PATH_MAX];
    // A relative path is relative to where the IDE was started
    if (path[0] != '/' && path[0] != '~') snprintf(expanded, sizeof(expanded), "%s/%s", APP.launch_dir, path);
    else snprintf(expanded, sizeof(expanded), "%s", path);
    if (!KC_NormalizeDirectory(expanded, directory, sizeof(directory))) {
        KC_AppStatus(true, "Not a directory: %s", path);
        return false;
    }
    KC_AppCloseProject();
    if (!KC_ExplorerInit(&APP.explorer, directory)) return false;
    snprintf(APP.project, sizeof(APP.project), "%s", directory);
    APP.project_open = true;
    KC_WorkspaceLoad(directory, &APP.workspace);
    KC_CommandsLoad(directory, &APP.commands);
    // Floating windows go back where they were (docked ones follow their slot)
    for (int i = 0; i < EKC_Win_Count; i++) {
        GUI_Window *window = GUI_GetWindow(KC_WIN_ID(i));
        KC_Placement *placement = &APP.workspace.windows[i];
        if (window != NULL && !placement->docked)
            window->shape = (Rectangle){ placement->x, placement->y, placement->width, placement->height };
    }
    for (int i = 0; i < APP.workspace.expanded_count; i++)
        if (KC_PathInside(directory, APP.workspace.expanded[i]))
            KC_ExplorerToggle(&APP.explorer, APP.workspace.expanded[i]);
    KC_ExplorerScan(&APP.explorer);
    for (int i = 0; i < APP.workspace.file_count; i++)
        if (KC_PathInside(directory, APP.workspace.files[i]) && access(APP.workspace.files[i], F_OK) == 0)
            KC_AppOpenFile(APP.workspace.files[i], APP.workspace.file_lines[i]);
    if (APP.workspace.selected >= 0 && APP.workspace.selected < APP.doc_count) KC_AppSelectDoc(APP.workspace.selected);
    KC_HistoryAdd(&APP.history, directory);
    KC_HistorySave(&APP.history);
    SetWindowTitle(TextFormat("%s - Kairos Commander", KC_Basename(directory)));
    KC_AppNewTerminal("shell", NULL);
    APP.editor_focus_request = APP.doc_count > 0;
    APP.term_focus_request   = APP.doc_count == 0;
    KC_AppStatus(false, "Opened %s", directory);
    return true;
}
// < PROJECT

// > POLL
static void KC_AppPollCommand(void)
{
    if (!APP.command_active || APP.command_ended > 0) return;
    int slot = APP.command_term[APP.last_command];
    if (slot < 0) { APP.command_active = false; return; }
    KC_Terminal *term = &APP.terms[slot];
    if (term->running) return;
    APP.command_ended = GetTime();
    const char *name = KC_CommandName(APP.last_command);
    if (term->exit_status == 0)
        KC_AppStatus(false, "%s finished OK in %.1f s", name, APP.command_ended - APP.command_started);
    else
        KC_AppStatus(true, "%s FAILED: exit %d after %.1f s", name, term->exit_status, APP.command_ended - APP.command_started);
}

void KC_AppPoll(double now)
{
    for (int i = 0; i < KC_MAX_TERMS; i++) {
        if (!APP.term_used[i]) continue;
        uint64_t before = APP.terms[i].output_bytes;
        KC_TermPoll(&APP.terms[i], now);
        if (APP.terms[i].output_bytes != before) APP.last_activity = now;
    }
    KC_AppPollCommand();
    if (!APP.project_open) return;
    if (now >= APP.next_disk_poll) {
        APP.next_disk_poll = now + KC_DISK_POLL_S;
        for (int i = 0; i < APP.doc_count; i++) {
            const char *name = KC_Basename(APP.docs[i].path);
            switch (KC_DocPollDisk(&APP.docs[i], now)) {
            case EKC_Disk_Reloaded: KC_AppStatus(false, "Reloaded %s: changed on disk (Ctrl+Z restores yours)", name); break;
            case EKC_Disk_Conflict: KC_AppStatus(true, "%s changed on disk and has unsaved changes", name); break;
            case EKC_Disk_Deleted:  KC_AppStatus(true, "%s was deleted on disk", name); break;
            default: break;
            }
        }
    }
    if (now >= APP.next_keep) {
        APP.next_keep = now + KC_KEEP_S;
        KC_AppKeepAll();
    }
    if (now >= APP.next_scan) {
        APP.next_scan = now + KC_SCAN_S;
        KC_ExplorerScan(&APP.explorer);
    }
}
// < POLL
#endif
// < MODULE: APP
