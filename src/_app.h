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
#include "_session.h"
#include "_sync.h"
#include "_backlog.h"
#include "_gamepad.h"

#define KC_MAX_DOCS         KC_MAX_OPEN_FILES
#define KC_MAX_TERMS        48      // Of every project: a session's go on in the background
#define KC_WIN_ID(win)      ((win) + 1)         // ImKairos window id of an EKC_Win
#define KC_LAUNCHER_ID      10
#define KC_ABOUT_ID         11
#define KC_DIFF_ID          12
#define KC_NEW_SHIP_ID      13
#define KC_ORBIT_ID         14              // The orbit, a window of its own
#define KC_MENU_H           26              // The menu bar at the top of the screen
#define KC_IMAGE_ID         15              // An image a ship names, in a window
#define KC_RESTART_ID       16              // A ship's version tried; what stopped a sync
// The desk's dock slots: two cockpits side by side, the orbit over the
// project (the explorer of the focused ship's worktree) at the right
#define KC_SLOT_AGENT_A     0
#define KC_SLOT_AGENT_B     1
#define KC_SLOT_ORBIT       2
#define KC_SLOT_FOLDER      3
#define KC_RENAME_ID        17              // A ship's new name
#define KC_RULES_ID         18              // What agents are told, and the project checked (_ui_check.h)
#define KC_RECENT_ID        19              // The recent projects, under the menu bar's File
#define KC_SAVE_SESSIONS_S  2.0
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
    EKC_ProjectTab_Home,        // The welcome, the first one at the start
    EKC_ProjectTab_Files,
    EKC_ProjectTab_Git,
    EKC_ProjectTab_Count
} EKC_ProjectTab;

// A restart: the checkout synced, built, then its executable started
typedef enum {
    EKC_Restart_None,
    EKC_Restart_Sync,
    EKC_Restart_Build,
    EKC_Restart_Conflicts,      // Not merged: what and where in restart_ref, restart_detail
    EKC_Restart_Blocked,        // git refused to merge (uncommitted changes in the way...)
    EKC_Restart_Failed,
    EKC_Restart_Cuts,           // The other version cannot take the running ships: the user decides
    EKC_Restart_Waits,          // Built; a ship's worktree is being made
} EKC_Restart;

// What a ship's first button runs (KC_AppShipRun)
typedef enum {
    EKC_ShipRun_Project,        // No branch of its own: the project, as F5
    EKC_ShipRun_Version,        // Integrate off: its worktree
    EKC_ShipRun_Integrated,     // Integrate on: the main checkout, where its work goes
    EKC_ShipRun_Restart,        // Integrate off on Kairos Commander itself: the IDE restarts with its version
} EKC_ShipRun;

// Monospaced text for the editor and the terminals: Unifont, drawn in cells
typedef struct {
    Font            font;
    int16_t         *glyph;         // Glyph index of each BMP codepoint, -1 if none
    int             fallback;
    Font            font_half;      // The same at 24 px for 1.5x, loaded the first time it is used
    float           scale;          // 1, 1.5, 2, 3 or 4
    float           cw, ch;         // Cell size in pixels
    bool            pixel;          // ASCII and Latin-1 from raylib's pixel font, the rest from Unifont
} KC_Mono;

typedef struct {
    // Project
    bool            project_open;
    char            project[KC_PATH_MAX];
    char            launch_dir[KC_PATH_MAX];
    KC_History      history;
    KC_Backlog      backlog;            // The tasks kept for later, per project (backlog.ini)
    KC_Workspace    workspace;
    KC_Settings     settings;
    KC_Commands     commands;
    int             project_tab;        // EKC_ProjectTab of the Project window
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
    // Documents: ImKairos's GUI_Document, edited by GUI_FileEditor
    GUI_Document    docs[KC_MAX_DOCS];
    int             doc_count;
    int             doc_selected;
    char            doc_labels[KC_MAX_DOCS][96];
    GUI_Tab         doc_tabs[KC_MAX_DOCS];
    GUI_Tabs        doc_strip;
    double          next_disk_poll;
    uint64_t        doc_kept[KC_MAX_DOCS];      // Version kept in unsaved/, 0 if none
    double          next_keep;
    // Editor view
    bool            editor_focus_request;
    bool            find_open;
    bool            find_focus_request;
    bool            find_case;
    char            find_text[256];
    // Terminals: every project's, the open project's in term_order
    KC_Terminal     terms[KC_MAX_TERMS];
    bool            term_used[KC_MAX_TERMS];
    uint64_t        term_owner[KC_MAX_TERMS];       // KC_Hash of its project directory
    int             term_command[KC_MAX_TERMS];     // EKC_Cmd it runs, -1 if none
    unsigned        term_seq[KC_MAX_TERMS];         // Opening order
    unsigned        term_next_seq;
    double          term_started[KC_MAX_TERMS], term_ended[KC_MAX_TERMS];
    uint64_t        owner;                  // KC_Hash of the open project
    int             term_count;             // The open project's slots, in tab order: term_order[]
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
    int             term_sel_slot;          // The terminal the selection is in
    int             term_sel_row0, term_sel_col0, term_sel_row1, term_sel_col1;
    // Sessions: Claude Code in a worktree each, the ships
    KC_Session      sessions[KC_MAX_SESSIONS];
    int             session_count;
    int             session;                // The selected one, -1 if none
    double          next_sessions_save;
    double          next_backlog;
    // Project commands
    EKC_Cmd         last_command;
    bool            command_active;                 // A command ran (status bar shows it)
    double          command_started, command_ended;
    // Layout
    Rectangle       limits;
    // Where the tree, the editor text and the terminal screen were drawn
    Rectangle       shape_project_tabs;
    Rectangle       shape_no_ship;          // The Project window's New ship..., drawn without a project
    Rectangle       shape_tree, shape_text, shape_screen;
    // Text, status
    KC_Mono         mono;
    char            status[512];
    bool            status_error;
    double          status_time;
    Texture2D       splash;
    Texture2D       wallpaper;      // _wallpaper.h's land, under the windows
    KC_Land         land;           // Its art and its frame
    Texture2D       plates;         // The Voronoi wallpaper instead, Options > Wallpaper
    unsigned        wallpaper_seed; // The same landscape again at another size
    double          wallpaper_resized;  // When the screen took a size the wallpaper is not made for
    double          started;
    double          last_activity;
    bool            opening_project;
    bool            quit;
    bool            restart;        // After quitting, the executable again (File > Restart)
    char            executable[KC_PATH_MAX];
    char            version[96];    // The branch, when it runs from a ship's worktree; empty from the main checkout
    char            version_home[96];       // and the main checkout's, where File > Build and restart goes back
    KC_Proc         rebuild;        // The sync, then the build, before a restart
    EKC_Restart     restart_step;
    int             restart_ship;           // The ship whose version it is, -1 for File > Build and restart
    char            restart_root[KC_PATH_MAX], restart_branch[96];
    char            restart_base[96];       // The main checkout's branch, merged into the ship's
    char            restart_ref[96];        // What was being merged
    char            restart_detail[900];    // The files in conflict, the error, or the ships it would cut
    char            restart_executable[KC_PATH_MAX];
    bool            restart_accepted;       // The user said yes to cutting them
    bool            handover_read;          // Its file is to be deleted (KC_AppHandoverDone)
} KC_App;

static KC_App APP;

// A terminal's screen with the keyboard: the Terminal window's or a cockpit's
#define KC_TERMINAL_FOCUS(slot)     ((void *)&APP.terms[slot])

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
// The status for what a check of the disk found in document `index`
void    KC_AppDiskChange(int index, EGUI_DocDisk disk);
void    KC_AppRunCommand(EKC_Cmd command);
void    KC_AppStop(void);
int     KC_AppNewTerminal(const char *title, char *const argv[]);
// A process in a terminal of `directory`'s project, open or not; its slot or -1
int     KC_AppSpawnTerminal(const char *directory, const char *title, char *const argv[]);
void    KC_AppCloseAllTerminals(void);
// The slot running `command` in the open project, -1 if none
int     KC_AppCommandSlot(EKC_Cmd command);
int     KC_AppStopCommands(void);
// Sessions
bool    KC_AppNewSession(const char *repo, const char *name, const char *prompt);
// A ship that watches over the others: without a prompt, it reports first
bool    KC_AppNewCommander(const char *repo, const char *name, const char *prompt);
bool    KC_AppRenameSession(int index, const char *name);   // false: it cannot have it, the status says why
int     KC_AppInOrbit(void);            // Ships out of the hangar: up to KC_MAX_ORBIT
bool    KC_AppRenameSession(int index, const char *name);   // false: not a name for it (the status says why)
int     KC_AppCommander(void);          // The selected ship's project's, or the last one; -1 if none
void    KC_AppEnterSession(int index);
void    KC_AppSetIntegrate(int index, bool integrate);
KC_Session *KC_AppSession(void);
bool    KC_AppSendToClaude(const char *text);
// Backlog: a task kept for later; launched as a new ship's (out of the list
// once it is launched); false when it cannot be
bool    KC_AppBacklogAdd(const char *repo, const char *text);
bool    KC_AppBacklogLaunch(const char *repo, int index);
// An instruction for a commander whose context has grown (settings' renew_at)
// starts another with it, the last ship then, and the old one goes to the
// hangar. Only an instruction does: nothing spends tokens by itself. False when
// it is not time, or it cannot be: it goes to the one there is
bool    KC_AppRelieveCommander(int index, const char *text);
void    KC_AppAnswerPermission(bool allow);
void    KC_AppSaveSessions(void);
// Syncs and builds the IDE's main checkout when it runs from one (also from a
// ship's worktree), then quits and starts it; conflicts or a build that fails
// leave the IDE as it was. Without a checkout, the executable on the disk again
void    KC_AppRestart(void);
bool    KC_AppIsItself(const char *root);   // A checkout of Kairos Commander, the IDE's own project
EKC_ShipRun KC_AppShipRun(int index);
// The main checkout of the open project (dev), built first: nobody built there
// what was integrated. In a terminal of the open project, its run; of Kairos
// Commander itself, the IDE restarts with it instead of opening a second one
void    KC_AppRunIntegrated(void);
bool    KC_AppMainBranch(char *out, size_t size);      // The one it runs; false without a project
// The same with a ship's worktree: its version, without merging it to dev
void    KC_AppRestartShip(int index);
void    KC_AppRestartAsk(int index);        // The Restart window for it, anew
bool    KC_AppShipRestarts(int index);      // Its worktree is one of Kairos Commander
bool    KC_AppRestartSend(void);            // What stopped the sync, to a new ship
void    KC_AppRestartAnyway(void);          // After EKC_Restart_Cuts
// Across the restart the processes of the terminals go on (_app.h, HANDOVER):
// what the next executable needs to take them, written; false when it cannot
bool    KC_AppHandOver(void);
int     KC_AppTakeOver(void);               // How many terminals it took
void    KC_AppHandoverDone(void);           // The IDE is up: its file goes away
void    KC_AppInterrupted(void);            // They will be closed: the turns cut go on after
void    KC_AppCloseTerminal(int order_index);
KC_Terminal *KC_AppSelectedTerminal(void);
bool    KC_AppTerminalFocused(void);    // Any terminal's screen has the keyboard
void    KC_AppPoll(double now);
void    KC_AppCaptureWorkspace(void);
void    KC_DeskApplyLayout(void);       // _ui_desk.h: the workspace's windows and dock slots
void    KC_DeskOpenWindow(EKC_Win win); // _ui_desk.h
bool    KC_SpaceSetHangar(int session, bool hangar);    // _ui_space.h
bool    KC_SpaceCockpitShown(int session);              // _ui_space.h
void    KC_DeskOpenRestart(void);       // _ui_desk.h: the Restart window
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

static void KC_AppVersion(void);

void KC_AppInit(void)
{
    // Now: once a build replaces it, its link says "(deleted)"
    ssize_t length = readlink("/proc/self/exe", APP.executable, sizeof(APP.executable) - 1);
    APP.executable[length > 0 ? length : 0] = '\0';
    // Already so when a restart came back to this one (KC_RestartNow)
    char *deleted = strstr(APP.executable, " (deleted)");
    if (deleted != NULL) *deleted = '\0';
    KC_AppVersion();
    APP.restart_ship    = -1;
    APP.doc_selected    = -1;
    APP.term_selected   = -1;
    APP.doc_strip       = (GUI_Tabs){ .selected = &APP.doc_selected, .tabs = APP.doc_tabs, .clicked = -1, .right_clicked = -1 };
    APP.term_strip      = (GUI_Tabs){ .selected = &APP.term_selected, .tabs = APP.term_tabs, .clicked = -1, .right_clicked = -1 };
    APP.session         = -1;
    KC_SettingsLoad(&APP.settings);
    KC_HistoryLoad(&APP.history);
    KC_BacklogLoad(&APP.backlog);
    KC_WorkspaceDefault(&APP.workspace);
}

// > RESTART
#define KC_BUILT        "/bin/dbg-linux/kairos-commander"
#define KC_BUILD_SCRIPT "/run/build-linux.sh"

static bool KC_AppBuilds(const char *root)
{
    char script[KC_PATH_MAX + 32];
    snprintf(script, sizeof(script), "%s" KC_BUILD_SCRIPT, root);
    return access(script, R_OK) == 0;
}

// The checkout the executable was built in; false for a copy somewhere else
static bool KC_AppCheckout(char *out, size_t size)
{
    size_t length = strlen(APP.executable), tail = sizeof(KC_BUILT) - 1;
    if (length <= tail || length - tail >= size || strcmp(APP.executable + length - tail, KC_BUILT) != 0) return false;
    snprintf(out, size, "%.*s", (int)(length - tail), APP.executable);
    return KC_AppBuilds(out);
}

// The branch it is, when it was built in a ship's worktree
static void KC_AppVersion(void)
{
    char root[KC_PATH_MAX], home[KC_PATH_MAX];
    APP.version[0] = APP.version_home[0] = '\0';
    if (!KC_AppCheckout(root, sizeof(root))) return;
    KC_SyncMainCheckout(root, home, sizeof(home));
    if (strcmp(root, home) == 0 || !KC_AppBuilds(home)) return;
    if (!KC_SyncBranch(root, APP.version, sizeof(APP.version))) snprintf(APP.version, sizeof(APP.version), "a worktree");
    if (!KC_SyncBranch(home, APP.version_home, sizeof(APP.version_home))) snprintf(APP.version_home, sizeof(APP.version_home), "main checkout");
}

// An executable that takes the running terminals has this text in it. The
// number changes when what it cannot read without changes: the lines of
// KC_AppHandOver and the values of EKC_Ship, EKC_Outbox, EKC_Cmd in them
static const char KC_HANDOVER[] = "KC-HANDOVER 1";

static bool KC_AppTakesOver(const char *executable)
{
    static char block[1 << 16];
    size_t kept = 0, got, length = sizeof(KC_HANDOVER);       // Its end too: 1 is not 10
    bool found = false;
    FILE *file = fopen(executable, "rb");
    if (file == NULL) return false;
    while (!found && (got = fread(block + kept, 1, sizeof(block) - kept, file)) > 0) {
        size_t total = kept + got;
        for (const char *p = block; !found && (p = memchr(p, 'K', (size_t)(block + total - p))) != NULL; p++)
            found = (size_t)(block + total - p) >= length && memcmp(p, KC_HANDOVER, length) == 0;
        kept = total < length ? total : length;
        memmove(block, block + total - kept, kept);
    }
    fclose(file);
    return found;
}

// In the middle of a turn
static bool KC_AppShipBusy(const KC_Session *session)
{
    return session->term >= 0 && APP.terms[session->term].running
        && (session->state == EKC_Ship_Working || session->state == EKC_Ship_Permission);
}

// Not without an executable: the IDE goes on
static void KC_AppRestartNow(const char *executable)
{
    if (access(executable, X_OK) != 0) {
        KC_AppStatus(true, "Cannot restart: no executable in %s", executable);
        APP.restart_step = EKC_Restart_Failed;
        snprintf(APP.restart_detail, sizeof(APP.restart_detail), "%s", APP.status);
        return;
    }
    if (executable != APP.restart_executable) snprintf(APP.restart_executable, sizeof(APP.restart_executable), "%s", executable);
    // git worktree add is not left half done
    for (int i = 0; i < APP.session_count; i++)
        if (APP.sessions[i].setup.running) { APP.restart_step = EKC_Restart_Waits; return; }
    APP.restart_detail[0] = '\0';
    for (int i = 0; i < APP.session_count && !APP.restart_accepted; i++) {
        size_t at = strlen(APP.restart_detail);
        if (KC_AppShipBusy(&APP.sessions[i]))
            snprintf(APP.restart_detail + at, sizeof(APP.restart_detail) - at, "%s\n", APP.sessions[i].name);
    }
    if (APP.restart_detail[0] != '\0' && !KC_AppTakesOver(executable)) {
        APP.restart_step = EKC_Restart_Cuts;
        KC_AppStatus(true, "Not restarted: that version would cut the ships at work");
        KC_DeskOpenRestart();
        return;
    }
    if (executable != APP.executable) snprintf(APP.executable, sizeof(APP.executable), "%s", executable);
    APP.restart_accepted = false;
    APP.restart_step = EKC_Restart_None;
    APP.restart = APP.quit = true;
}

void KC_AppRestartAnyway(void)
{
    if (APP.restart_step != EKC_Restart_Cuts) return;
    APP.restart_accepted = true;
    KC_AppRestartNow(APP.restart_executable);
}

static void KC_AppRestartFailed(const char *detail)
{
    APP.restart_step = EKC_Restart_Failed;
    snprintf(APP.restart_detail, sizeof(APP.restart_detail), "%s", detail);
    KC_AppStatus(true, "Not restarted, %s", detail);
    APP.status_time += 20;      // Longer than other messages
}

// Syncs and builds `root`, then restarts with what it built
static void KC_AppRestartFrom(const char *root, int ship)
{
    snprintf(APP.restart_root, sizeof(APP.restart_root), "%s", root);
    if (!KC_SyncBranch(root, APP.restart_branch, sizeof(APP.restart_branch))) snprintf(APP.restart_branch, sizeof(APP.restart_branch), "HEAD");
    APP.restart_ship        = ship;
    APP.restart_accepted    = false;
    APP.restart_detail[0]   = '\0';
    APP.restart_ref[0]      = '\0';
    KC_AppSaveAll();
    KC_ProcFree(&APP.rebuild);
    if (!KC_SyncStart(&APP.rebuild, root)) { KC_AppRestartFailed("the sync does not start"); return; }
    APP.restart_step = EKC_Restart_Sync;
}

void KC_AppRestart(void)
{
    char root[KC_PATH_MAX], home[KC_PATH_MAX];
    if (APP.rebuild.running) return;
    APP.restart_accepted = false;
    if (!KC_AppCheckout(root, sizeof(root))) {
        KC_AppRestartNow(APP.executable);
        return;
    }
    KC_SyncMainCheckout(root, home, sizeof(home));
    KC_AppRestartFrom(KC_AppBuilds(home) ? home : root, -1);
}

bool KC_AppIsItself(const char *root)
{
    char path[KC_PATH_MAX + 32];
    snprintf(path, sizeof(path), "%s/src/_ui_desk.h", root);
    return access(path, R_OK) == 0 && KC_AppBuilds(root);
}

bool KC_AppShipRestarts(int index)
{
    return index >= 0 && index < APP.session_count && APP.sessions[index].worktree && KC_AppIsItself(APP.sessions[index].dir);
}

EKC_ShipRun KC_AppShipRun(int index)
{
    if (index < 0 || index >= APP.session_count || !KC_SessionCanIntegrate(&APP.sessions[index])) return EKC_ShipRun_Project;
    if (APP.sessions[index].integrate) return EKC_ShipRun_Integrated;
    return KC_AppShipRestarts(index) ? EKC_ShipRun_Restart : EKC_ShipRun_Version;
}

void KC_AppRestartShip(int index)
{
    if (APP.rebuild.running || !KC_AppShipRestarts(index)) return;
    KC_AppRestartFrom(APP.sessions[index].dir, index);
}

void KC_AppRestartAsk(int index)
{
    if (!KC_AppShipRestarts(index)) return;
    if (!APP.rebuild.running) {
        char home[KC_PATH_MAX];
        APP.restart_step = EKC_Restart_None;
        APP.restart_ship = index;
        KC_SyncMainCheckout(APP.sessions[index].dir, home, sizeof(home));
        if (!KC_SyncBranch(home, APP.restart_base, sizeof(APP.restart_base))) snprintf(APP.restart_base, sizeof(APP.restart_base), "the main checkout");
    }
    KC_DeskOpenRestart();
}

bool KC_AppRestartSend(void)
{
    if (APP.restart_step != EKC_Restart_Conflicts && APP.restart_step != EKC_Restart_Blocked) return false;
    char home[KC_PATH_MAX], prompt[sizeof(APP.sessions[0].prompt)], name[sizeof(APP.sessions[0].name)];
    KC_SyncMainCheckout(APP.restart_root, home, sizeof(home));
    KC_SyncPrompt(APP.restart_root, APP.restart_branch, APP.restart_ref, APP.restart_detail, prompt, sizeof(prompt));
    snprintf(name, sizeof(name), "Merge %s", APP.restart_ship >= 0 ? APP.sessions[APP.restart_ship].name : APP.restart_ref);
    if (!KC_AppNewSession(home, name, prompt)) return false;
    APP.restart_step = EKC_Restart_None;
    return true;
}

// The build's whole output in a file, its first error told
static void KC_AppBuildFailed(void)
{
    char path[KC_PATH_MAX + 32], detail[sizeof(APP.restart_detail)];
    snprintf(path, sizeof(path), "%s/bin", APP.restart_root);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/bin/restart-build.log", APP.restart_root);
    FILE *log = fopen(path, "w");
    if (log != NULL) {
        fputs(APP.rebuild.out, log);
        fclose(log);
    }
    const char *line = APP.rebuild.out, *error = strstr(line, "error");
    for (const char *p = line; error != NULL && p < error; p++)
        if (*p == '\n') line = p + 1;
    snprintf(detail, sizeof(detail), "the build failed (bin/restart-build.log): %.*s", (int)strcspn(line, "\n"), line);
    KC_AppRestartFailed(detail);
}

// The sync ended: the build, or what stopped it in the Restart window
static void KC_AppSynced(void)
{
    char *out = APP.rebuild.out, synced[200];
    int status = APP.rebuild.exit_status;
    size_t first = strcspn(out, "\n");
    if (status == KC_SYNC_CONFLICTS || status == KC_SYNC_BLOCKED) {
        APP.restart_step = status == KC_SYNC_CONFLICTS ? EKC_Restart_Conflicts : EKC_Restart_Blocked;
        snprintf(APP.restart_ref, sizeof(APP.restart_ref), "%.*s", (int)first, out);
        snprintf(APP.restart_detail, sizeof(APP.restart_detail), "%s", out[first] ? out + first + 1 : "");
        KC_AppStatus(true, status == KC_SYNC_CONFLICTS ? "Not restarted: %s and %s have conflicts" : "Not restarted: git does not merge %s into %s",
            APP.restart_ref, APP.restart_branch);
        KC_DeskOpenRestart();
        return;
    }
    if (status != 0) {
        snprintf(synced, sizeof(synced), "the sync failed: %.*s", (int)first, out);
        KC_AppRestartFailed(synced);
        return;
    }
    snprintf(APP.restart_detail, sizeof(APP.restart_detail), "%.*s", (int)first, out);
    KC_ProcFree(&APP.rebuild);
    // Built, and with every library it needs: the loader says it without running
    // it. Once started it cannot come back
    char *argv[] = { "/bin/sh", "-c", "sh run/build-linux.sh || exit 1; missing=$(LD_TRACE_LOADED_OBJECTS=1 ." KC_BUILT " 2>&1 | grep -E '=> not found|version .* not found')"
        "; [ -z \"$missing\" ] || { echo \"error: it does not start: $missing\"; exit 1; }", NULL };
    if (KC_ProcStart(&APP.rebuild, APP.restart_root, argv)) APP.restart_step = EKC_Restart_Build;
    else KC_AppRestartFailed("the build does not start");
}

static void KC_AppPollRestart(void)
{
    if (APP.restart_step == EKC_Restart_Waits) KC_AppRestartNow(APP.restart_executable);
    if (!APP.rebuild.running) return;
    bool syncing = APP.restart_step == EKC_Restart_Sync;
    if (KC_ProcPoll(&APP.rebuild)) {
        char built[KC_PATH_MAX + 64];
        snprintf(built, sizeof(built), "%s" KC_BUILT, APP.restart_root);
        if (syncing) KC_AppSynced();
        else if (APP.rebuild.exit_status == 0) KC_AppRestartNow(built);
        else KC_AppBuildFailed();
    } else if (syncing) {       // Said for as long as it takes
        KC_AppStatus(false, "Syncing %s, then it builds and restarts...", APP.restart_branch);
    } else {
        KC_AppStatus(false, "%s. Building %s, then it restarts...", APP.restart_detail, APP.restart_branch);
    }
}
// < RESTART

// > UNSAVED TEXT
static bool KC_AppUnsavedPath(const char *file, char *out, size_t size)
{
    char directory[KC_PATH_MAX], name[64];
    if (!KC_ConfigPath("unsaved", directory, sizeof(directory))) return false;
    mkdir(directory, 0700);
    snprintf(name, sizeof(name), "unsaved/%016llx.txt", (unsigned long long)KC_Hash(file, strlen(file)));
    return KC_ConfigPath(name, out, size);
}

static void KC_AppKeepUnsaved(const GUI_Document *doc)
{
    char path[KC_PATH_MAX];
    if (!KC_AppUnsavedPath(doc->path, path, sizeof(path))) return;
    FILE *file = fopen(path, "wb");
    if (file == NULL) return;
    fwrite(doc->text, 1, doc->length, file);
    fclose(file);
}

// Puts back the unsaved text kept for this file, if any, as an undoable edit
static void KC_AppRestoreUnsaved(GUI_Document *doc)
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
        doc->coalesce = false;      // One undo step of its own
        GUI_DocReplace(doc, 0, doc->length, text, (size_t)size);
        doc->coalesce = false;
        GUI_DocSetCursor(doc, cursor < doc->length ? cursor : doc->length, false);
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
        GUI_Document *doc = &APP.docs[i];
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
        if (!GUI_DocOpen(&APP.docs[index], path, error, (int)sizeof(error))) {
            KC_AppStatus(true, "Cannot open %s: %s", KC_Basename(path), error);
            return false;
        }
        APP.doc_count++;
        APP.doc_kept[index] = 0;
        KC_AppRestoreUnsaved(&APP.docs[index]);
        if (APP.docs[index].dirty) APP.doc_kept[index] = APP.docs[index].version;
        if (line > 0) GUI_DocSetCursor(&APP.docs[index], GUI_DocLineStart(&APP.docs[index], line), false);
    }
    KC_AppSelectDoc(index);
    APP.editor_focus_request        = true;
    APP.docs[index].ensure_visible  = true;
    KC_AppShowWindow(EKC_Win_Editor);
    return true;
}

void KC_AppCloseDoc(int index)
{
    if (index < 0 || index >= APP.doc_count) return;
    KC_AppForgetUnsaved(APP.docs[index].path);
    GUI_DocClose(&APP.docs[index]);
    memmove(&APP.doc_kept[index], &APP.doc_kept[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(uint64_t));
    memmove(&APP.docs[index], &APP.docs[index + 1], (size_t)(APP.doc_count - index - 1) * sizeof(GUI_Document));
    APP.doc_count--;
    memset(&APP.docs[APP.doc_count], 0, sizeof(GUI_Document));
    if (APP.doc_selected >= APP.doc_count) APP.doc_selected = APP.doc_count - 1;
    else if (APP.doc_selected > index) APP.doc_selected--;
    if (APP.doc_selected >= 0) KC_AppSelectDoc(APP.doc_selected);
}

bool KC_AppSaveDoc(int index)
{
    char error[128];
    if (index < 0 || index >= APP.doc_count) return false;
    GUI_Document *doc = &APP.docs[index];
    if (doc->conflict) {
        KC_AppStatus(true, "%s changed on disk: choose Reload or Keep mine first", KC_Basename(doc->path));
        return false;
    }
    if (!GUI_DocSave(doc, error, (int)sizeof(error))) {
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

bool KC_AppTerminalFocused(void)
{
    for (int i = 0; i < KC_MAX_TERMS; i++)
        if (GUI_CTX.temp->control_focus_ptr == KC_TERMINAL_FOCUS(i)) return true;
    return false;
}

static int KC_AppTermSlot(void)
{
    for (int i = 0; i < KC_MAX_TERMS; i++)
        if (!APP.term_used[i]) return i;
    return -1;
}

// The open project's terminals, in the order they were opened
static void KC_AppListTerminals(void)
{
    int selected = KC_AppSelectedTerminal() != NULL ? APP.term_order[APP.term_selected] : -1;
    APP.term_count      = 0;
    APP.term_selected   = -1;
    if (!APP.project_open) return;
    for (int i = 0; i < KC_MAX_TERMS; i++) {
        if (!APP.term_used[i] || APP.term_owner[i] != APP.owner) continue;
        int at = APP.term_count++;
        while (at > 0 && APP.term_seq[APP.term_order[at - 1]] > APP.term_seq[i]) {
            APP.term_order[at] = APP.term_order[at - 1];
            at--;
        }
        APP.term_order[at] = i;
    }
    for (int i = 0; i < APP.term_count; i++)
        if (APP.term_order[i] == selected) APP.term_selected = i;
    if (APP.term_selected < 0 && APP.term_count > 0) APP.term_selected = APP.term_count - 1;
}

static void KC_AppSelectTermSlot(int slot)
{
    for (int i = 0; i < APP.term_count; i++)
        if (APP.term_order[i] == slot) APP.term_selected = i;
    APP.term_focus_request  = true;
    APP.term_has_selection  = false;
    KC_AppShowWindow(EKC_Win_Terminal);
}

int KC_AppSpawnTerminal(const char *directory, const char *title, char *const argv[])
{
    int slot = KC_AppTermSlot();
    if (slot < 0) {
        KC_AppStatus(true, "All %d terminals are in use: close one", KC_MAX_TERMS);
        return -1;
    }
    KC_Terminal *term = &APP.terms[slot];
    if (!KC_TermInit(term, 24, 80)) return -1;
    bool started = argv != NULL ? KC_TermSpawn(term, title, directory, argv) : KC_TermSpawnShell(term, directory);
    if (!started) {
        KC_TermClose(term);
        KC_AppStatus(true, "Cannot start %s", title);
        return -1;
    }
    APP.term_used[slot]     = true;
    APP.term_owner[slot]    = KC_Hash(directory, strlen(directory));
    APP.term_command[slot]  = -1;
    APP.term_seq[slot]      = ++APP.term_next_seq;
    APP.term_view[slot]     = 0;
    APP.term_sb_seen[slot]  = 0;
    APP.term_started[slot]  = GetTime();
    APP.term_ended[slot]    = 0;
    KC_AppListTerminals();
    return slot;
}

// Starts a process in a new terminal tab, in the project directory; returns
// its slot or -1
int KC_AppNewTerminal(const char *title, char *const argv[])
{
    if (!APP.project_open) return -1;
    int slot = KC_AppSpawnTerminal(APP.project, title, argv);
    if (slot >= 0) KC_AppSelectTermSlot(slot);
    return slot;
}

static void KC_AppFreeTerminal(int slot)
{
    KC_TermClose(&APP.terms[slot]);
    APP.term_used[slot] = false;
    for (int i = 0; i < APP.session_count; i++)
        if (APP.sessions[i].term == slot) APP.sessions[i].term = -1;
}

void KC_AppCloseTerminal(int order_index)
{
    if (order_index < 0 || order_index >= APP.term_count) return;
    KC_AppFreeTerminal(APP.term_order[order_index]);
    memmove(&APP.term_order[order_index], &APP.term_order[order_index + 1], (size_t)(APP.term_count - order_index - 1) * sizeof(int));
    APP.term_count--;
    if (APP.term_selected >= APP.term_count) APP.term_selected = APP.term_count - 1;
    APP.term_has_selection = false;
}

void KC_AppCloseAllTerminals(void)
{
    for (int i = 0; i < KC_MAX_TERMS; i++)
        if (APP.term_used[i]) KC_AppFreeTerminal(i);
    APP.term_count      = 0;
    APP.term_selected   = -1;
}

int KC_AppCommandSlot(EKC_Cmd command)
{
    for (int i = 0; i < KC_MAX_TERMS; i++)
        if (APP.term_used[i] && APP.term_owner[i] == APP.owner && APP.term_command[i] == (int)command) return i;
    return -1;
}

// `text` in `directory`, as the `command` of the open project: in its own
// terminal tab (reused next time). Unsaved files are saved first.
static void KC_AppRunIn(EKC_Cmd command, const char *name, const char *directory, const char *text)
{
    int slot = KC_AppCommandSlot(command);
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
        if (!KC_TermSpawnCommand(&APP.terms[slot], name, directory, text)) {
            KC_AppStatus(true, "Cannot start %s", name);
            return;
        }
        KC_AppSelectTermSlot(slot);
    } else {
        char *argv[] = { "/bin/sh", "-c", (char *)text, NULL };
        slot = KC_AppSpawnTerminal(directory, name, argv);
        if (slot < 0) return;
        APP.term_owner[slot] = APP.owner;       // Also when it runs somewhere else
        KC_AppListTerminals();
        KC_AppSelectTermSlot(slot);
        APP.term_command[slot] = command;
    }
    char banner[2 * KC_COMMAND_MAX + 200];
    snprintf(banner, sizeof(banner), "\033[7m %s \033[0m %s\r\n", name, text);
    KC_TermEcho(&APP.terms[slot], banner);
    APP.last_command        = command;
    APP.command_active      = true;
    APP.command_started     = GetTime();
    APP.command_ended       = 0;
    APP.term_started[slot]  = APP.command_started;
    APP.term_ended[slot]    = 0;
    KC_AppStatus(false, "Running %s: %s", name, text);
}

// Build, run, test or clean of the open project
void KC_AppRunCommand(EKC_Cmd command)
{
    const char *text = KC_CommandText(command);
    const char *name = KC_CommandName(command);
    if (!APP.project_open) return;
    if (text[0] == '\0') KC_AppStatus(true, "No %s command: add it to %s (Commands button)", name, KC_PROJECT_INI);
    else KC_AppRunIn(command, name, APP.project, text);
}

bool KC_AppMainBranch(char *out, size_t size)
{
    char home[KC_PATH_MAX];
    out[0] = '\0';
    if (!APP.project_open) return false;
    KC_SyncMainCheckout(APP.project, home, sizeof(home));
    if (!KC_SyncBranch(home, out, size)) snprintf(out, size, "main checkout");
    return true;
}

void KC_AppRunIntegrated(void)
{
    char home[KC_PATH_MAX], branch[96], name[110], text[2 * KC_COMMAND_MAX + 16];
    KC_Commands commands;
    if (!KC_AppMainBranch(branch, sizeof(branch))) { KC_AppStatus(true, "No project is open"); return; }
    KC_SyncMainCheckout(APP.project, home, sizeof(home));
    if (KC_AppIsItself(home)) {
        if (!APP.rebuild.running) KC_AppRestartFrom(home, -1);
        return;
    }
    KC_CommandsLoad(home, &commands);
    if (commands.run[0] == '\0') {
        KC_AppStatus(true, "No run command in %s: add it to its %s", home, KC_PROJECT_INI);
        return;
    }
    if (commands.build[0] != '\0') snprintf(text, sizeof(text), "(%s) && (%s)", commands.build, commands.run);
    else snprintf(text, sizeof(text), "%s", commands.run);
    snprintf(name, sizeof(name), "run %s", branch);
    KC_AppRunIn(EKC_Cmd_Run, name, home, text);
}

// Stops the last command if it runs, otherwise the selected terminal
// Slot `slot` runs a ship's Claude Code
static bool KC_AppIsClaudeTerm(int slot)
{
    for (int i = 0; i < APP.session_count; i++)
        if (APP.sessions[i].term == slot) return true;
    return false;
}

// Stops the open project's commands that run (build, run, test, clean:
// each its process group, SIGTERM then SIGKILL); how many. A ship's Claude
// Code is never one of them.
int KC_AppStopCommands(void)
{
    int stopped = 0;
    for (int i = 0; i < KC_MAX_TERMS; i++) {
        if (!APP.term_used[i] || APP.term_owner[i] != APP.owner || APP.term_command[i] < 0 || !APP.terms[i].running) continue;
        if (KC_AppIsClaudeTerm(i)) continue;
        KC_TermStop(&APP.terms[i], GetTime());
        stopped++;
    }
    return stopped;
}

// Shift+F5 and a cockpit's STOP: the open project's commands, only (a
// shell or Claude Code is stopped in its own terminal, Ctrl+C)
void KC_AppStop(void)
{
    int stopped = KC_AppStopCommands();
    KC_Session *ship = KC_AppSession();
    const char *where = ship != NULL && APP.project_open && strcmp(APP.project, ship->dir) == 0 ? ship->name : KC_Basename(APP.project);
    if (stopped > 0) KC_AppStatus(false, "%s: stopping %d command%s...", where, stopped, stopped == 1 ? "" : "s");
    else KC_AppStatus(false, "%s: no build, run or test is running", where);
}

// < TERMINALS

// > WINDOWS
void KC_AppShowWindow(EKC_Win win)
{
    if (APP.opening_project) return;
    // Opened the first time it is needed (the desk starts without it)
    if (GUI_GetWindow(KC_WIN_ID(win)) == NULL) KC_DeskOpenWindow(win);
    GUI_Window *window = GUI_GetWindow(KC_WIN_ID(win));
    if (window == NULL) return;
    if (window->minimized) GUI_RestoreWindow(window->id);
    GUI_RaiseWindow(window->id);
}
// < WINDOWS

// > PROJECT
void KC_AppCaptureWorkspace(void)
{
    KC_Workspace *workspace = &APP.workspace;
    workspace->file_count = 0;
    for (int i = 0; i < APP.doc_count && i < KC_MAX_OPEN_FILES; i++) {
        snprintf(workspace->files[i], KC_PATH_MAX, "%s", APP.docs[i].path);
        workspace->file_lines[i] = GUI_DocLineOf(&APP.docs[i], APP.docs[i].cursor);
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
        GUI_DocClose(&APP.docs[i]);
    }
    APP.doc_count       = 0;
    APP.doc_selected    = -1;
    // Its terminals go on (a session's Claude Code, a build): they show again
    // when the project opens
    KC_ExplorerFree(&APP.explorer);
    APP.project_open    = false;
    APP.project[0]      = '\0';
    APP.owner           = 0;
    KC_AppListTerminals();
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
    APP.owner        = KC_Hash(directory, strlen(directory));
    KC_AppListTerminals();
    KC_WorkspaceLoad(directory, &APP.workspace);
    KC_CommandsLoad(directory, &APP.commands);
    // The windows go back where they were, docked or floating
    KC_DeskApplyLayout();
    for (int i = 0; i < APP.workspace.expanded_count; i++)
        if (KC_PathInside(directory, APP.workspace.expanded[i]))
            KC_ExplorerToggle(&APP.explorer, APP.workspace.expanded[i]);
    KC_ExplorerScan(&APP.explorer);
    APP.opening_project = true;
    for (int i = 0; i < APP.workspace.file_count; i++)
        if (KC_PathInside(directory, APP.workspace.files[i]) && access(APP.workspace.files[i], F_OK) == 0)
            KC_AppOpenFile(APP.workspace.files[i], APP.workspace.file_lines[i]);
    if (APP.workspace.selected >= 0 && APP.workspace.selected < APP.doc_count) KC_AppSelectDoc(APP.workspace.selected);
    APP.opening_project = false;
    // A session's worktree is not a project of the history
    bool worktree = false;
    for (int i = 0; i < APP.session_count; i++)
        worktree |= APP.sessions[i].worktree && strcmp(APP.sessions[i].dir, directory) == 0;
    if (!worktree) {
        KC_HistoryAdd(&APP.history, directory);
        KC_HistorySave(&APP.history);
    }
    SetWindowTitle(TextFormat("%s - Kairos Commander", KC_Basename(directory)));
    if (APP.term_count == 0) KC_AppNewTerminal("shell", NULL);
    APP.editor_focus_request = APP.doc_count > 0;
    APP.term_focus_request   = APP.doc_count == 0;
    KC_AppStatus(false, "Opened %s", directory);
    return true;
}
// < PROJECT

// > SESSIONS
KC_Session *KC_AppSession(void)
{
    return APP.session >= 0 && APP.session < APP.session_count ? &APP.sessions[APP.session] : NULL;
}

void KC_AppSaveSessions(void)
{
    if (!KC_SessionsSave(APP.sessions, APP.session_count)) return;
    for (int i = 0; i < APP.session_count; i++) APP.sessions[i].dirty = false;
}

// Claude Code in the session's directory, with the hooks that report to it:
// a new conversation, or the session's own resumed
static void KC_AppStartClaude(KC_Session *session)
{
    static char store[KC_CLAUDE_ARGS_MAX];
    char *argv[16];
    if (KC_SessionClaudeArgs(session, store, sizeof(store), argv, 16) == 0) return;
    if (session->term >= 0) {
        KC_AppFreeTerminal(session->term);
        KC_AppListTerminals();
    }
    session->term = KC_AppSpawnTerminal(session->dir, "claude", argv);
    if (session->term < 0) {
        session->state = EKC_Ship_Dormant;
        return;
    }
    session->state          = EKC_Ship_Launching;
    session->claude_ready   = false;
    session->claude_since   = GetTime();
    session->dirty          = true;
    snprintf(session->activity, sizeof(session->activity), session->started ? "Resuming Claude Code" : "Starting Claude Code");
}

int KC_AppInOrbit(void)
{
    int count = 0;
    for (int i = 0; i < APP.session_count; i++) count += !APP.sessions[i].hangar;
    return count;
}

// `base`, numbered if another ship has it
static void KC_AppFreeName(const char *base, char *out, size_t size)
{
    snprintf(out, size, "%s", base);
    for (int number = 2, i = 0; i < APP.session_count; i++) {
        if (strcmp(APP.sessions[i].name, out) != 0) continue;
        snprintf(out, size, "%.*s %d", (int)size - 8, base, number++);
        i = -1;
    }
}

static bool KC_AppLaunch(const char *repo, const char *name, const char *prompt, bool commander)
{
    char directory[KC_PATH_MAX], expanded[KC_PATH_MAX];
    if (KC_AppInOrbit() >= KC_MAX_ORBIT || APP.session_count == KC_MAX_SESSIONS) {
        if (APP.session_count == KC_MAX_SESSIONS) KC_AppStatus(true, "%d ships already, the most that are kept", KC_MAX_SESSIONS);
        else KC_AppStatus(true, "%d ships in orbit already: send one to the hangar first", KC_MAX_ORBIT);
        return false;
    }
    if (repo[0] != '/' && repo[0] != '~') snprintf(expanded, sizeof(expanded), "%s/%s", APP.launch_dir, repo);
    else snprintf(expanded, sizeof(expanded), "%s", repo);
    if (!KC_NormalizeDirectory(expanded, directory, sizeof(directory))) {
        KC_AppStatus(true, "Not a directory: %s", repo);
        return false;
    }
    // Without a name, one from its prompt; numbered if another ship has it
    char automatic[sizeof(APP.sessions[0].name)];
    while (*name == ' ') name++;
    if (name[0] == '\0') {
        char base[sizeof(automatic) - 8];
        if (commander) snprintf(base, sizeof(base), "Commander");
        else KC_SessionAutoName(prompt, directory, base, sizeof(base));
        KC_AppFreeName(base, automatic, sizeof(automatic));
        name = automatic;
    }
    KC_Session *session = &APP.sessions[APP.session_count];
    if (!KC_SessionNew(session, directory, name, prompt)) {
        KC_AppStatus(true, "Cannot make a session in %s", directory);
        return false;
    }
    session->commander = commander || KC_SessionCalledCommander(session);
    APP.session_count++;
    KC_HistoryAdd(&APP.history, directory);
    KC_HistorySave(&APP.history);
    KC_AppSaveSessions();
    KC_AppStatus(false, "Ship %s launched%s", session->name, session->worktree ? ": making its worktree" : "");
    return true;
}

bool KC_AppNewSession(const char *repo, const char *name, const char *prompt)
{
    return KC_AppLaunch(repo, name, prompt, false);
}

bool KC_AppNewCommander(const char *repo, const char *name, const char *prompt)
{
    return KC_AppLaunch(repo, name, prompt[0] != '\0' ? prompt : KC_COMMANDER_PROMPT, true);
}

bool KC_AppRelieveCommander(int index, const char *text)
{
    // The newest of its project: one that was relieved and is spoken to again goes on.
    // A command of Claude Code's (/compact) is for the one there is
    if (index < 0 || index != KC_AppCommander() || text[0] == '\0' || text[0] == '/'
        || APP.session_count == KC_MAX_SESSIONS || strlen(text) >= sizeof(APP.sessions[0].prompt)
        || !KC_SessionWorn(&APP.sessions[index], APP.settings.renew_at * 1000L, APP.settings.renew_cold_at * 1000L, (long)time(NULL))) return false;
    KC_Session *old = &APP.sessions[index], *session = &APP.sessions[APP.session_count];
    // The same name, with the next number
    char base[sizeof(old->name)], name[sizeof(old->name)];
    snprintf(base, sizeof(base), "%s", old->name);
    size_t length = strlen(base), digits = length;
    while (digits > 0 && base[digits - 1] >= '0' && base[digits - 1] <= '9') digits--;
    if (digits < length && digits > 1 && base[digits - 1] == ' ') base[digits - 1] = '\0';
    KC_AppFreeName(base, name, sizeof(name));
    if (!KC_SessionRelieve(session, old, name, text)) return false;
    APP.session_count++;
    KC_SpaceSetHangar(index, true);
    KC_AppSaveSessions();
    KC_AppStatus(false, "%s relieves %s, which had %ldK of context", name, old->name, old->ctx_tokens / 1000);
    return true;
}

// Only its name: its branch, its worktree and its Claude Code session stay.
// Claude Code is told it (-n) the next time it starts
bool KC_AppRenameSession(int index, const char *name)
{
    if (index < 0 || index >= APP.session_count) return false;
    KC_Session *session = &APP.sessions[index];
    char text[sizeof(session->name)];
    snprintf(text, sizeof(text), "%s", name);
    char *trimmed = KC_Trim(text);
    if (trimmed[0] == '\0') { KC_AppStatus(true, "A ship needs a name"); return false; }
    // A commander's orders find the ships by their names
    for (int i = 0; i < APP.session_count; i++)
        if (i != index && strcasecmp(APP.sessions[i].name, trimmed) == 0) {
            KC_AppStatus(true, "Another ship is called %s", APP.sessions[i].name);
            return false;
        }
    // That name makes a commander of a ship when the sessions are read
    char old[sizeof(session->name)];
    snprintf(old, sizeof(old), "%s", session->name);
    snprintf(session->name, sizeof(session->name), "%s", trimmed);
    if (!session->commander && KC_SessionCalledCommander(session)) {
        snprintf(session->name, sizeof(session->name), "%s", old);
        KC_AppStatus(true, "%s is the name of a commander", trimmed);
        return false;
    }
    session->dirty = true;
    KC_AppStatus(false, "%s is now %s", old, session->name);
    return true;
}

int KC_AppCommander(void)
{
    const KC_Session *selected = KC_AppSession();
    int last = -1;
    for (int i = APP.session_count - 1; i >= 0; i--) {
        if (!APP.sessions[i].commander) continue;
        if (i == APP.session || (selected != NULL && strcmp(APP.sessions[i].repo, selected->repo) == 0)) return i;
        if (last < 0) last = i;
    }
    return last;
}

// An instruction of a commander into a ship's outbox; its Claude Code starts
// if it was not running. What stopped it, NULL if nothing did
static const char *KC_AppTellShip(KC_Session *session, const char *text)
{
    if (text[0] == '\0') return "no instruction";
    if (session->state == EKC_Ship_Failed) return "it has no worktree";
    if (!KC_SessionOutboxPut(session, text)) return "its last instruction has not arrived yet, or this one is too long";
    if (session->state == EKC_Ship_Dormant) KC_AppStartClaude(session);
    return session->state == EKC_Ship_Dormant ? "its Claude Code does not start; the instruction is kept" : NULL;
}

// Option wake_after_limit: a ship whose turn the plan's limit stopped (its
// StopFailure) is told to go on once the limit resets, a little after the
// time its status line gave; not one in the hangar
#define KC_LIMIT_WAKE_S     60
#define KC_LIMIT_WAKE_TEXT  "The plan's limit has reset: go on with your task where it stopped."
static void KC_AppWakeAfterLimit(KC_Session *session)
{
    if (!APP.settings.wake_after_limit || session->limit_stop <= 0 || session->hangar) return;
    if (session->state != EKC_Ship_Waiting && session->state != EKC_Ship_Dormant) return;
    long wake = KC_SessionLimitWake(session, KC_SessionPlan(APP.sessions, APP.session_count));
    if (wake <= 0 || (long)time(NULL) < wake + KC_LIMIT_WAKE_S) return;
    if (KC_AppTellShip(session, KC_LIMIT_WAKE_TEXT) != NULL) return;     // Tried again later
    session->limit_stop = 0;
    session->dirty      = true;
    KC_AppStatus(false, "%s: the plan's limit reset, it goes on", session->name);
}

// A done ship to the hangar, once: brought back, it stays until it works
// again. Not the selected one, while the user may be reading it
static void KC_AppPark(int index, bool any)
{
    KC_Session *session = &APP.sessions[index];
    if (session->parked && KC_SessionWorksAgain(session)) { session->parked = false; session->dirty = true; }
    if (!KC_SessionDone(session) || (session->parked && !any) || (index == APP.session && !any)) return;
    bool away = session->hangar;
    if (!away && !KC_SpaceSetHangar(index, true)) return;
    // Which work ended, not only which ship: said longer than other messages
    if (!away) {
        char asked[120];
        KC_SessionTitle(session, asked, sizeof(asked));
        if (asked[0] != '\0') KC_AppStatus(false, "Done: %s (%s, in the hangar)", asked, session->name);
        else KC_AppStatus(false, "%s is done: in the hangar", session->name);
        APP.status_time += 12;
    }
    session->parked = true;
    session->dirty  = true;
}

// Spoken to in the hangar, it goes back to the orbit to work there; a full
// orbit makes room with the ships that are done
static void KC_AppLaunchToWork(int index)
{
    if (!APP.sessions[index].hangar) return;
    for (int i = 0; i < APP.session_count && KC_AppInOrbit() >= KC_MAX_ORBIT; i++)
        if (!APP.sessions[i].hangar && i != index) KC_AppPark(i, true);
    if (!KC_SpaceSetHangar(index, false)) return;
    APP.sessions[index].parked = false;
}

// A ship launched without a task has the project's name ("repo", "repo 2"):
// its first instruction names it, as a prompt would have
static void KC_AppNameByWork(int index)
{
    KC_Session *session = &APP.sessions[index];
    const char *project = KC_Basename(session->repo);
    size_t length = strlen(project);
    if (session->commander || session->prompt[0] != '\0' || strncmp(session->name, project, length) != 0
        || (session->name[length] != '\0' && (session->name[length] != ' ' || !isdigit((unsigned char)session->name[length + 1])))) return;
    const char *first = NULL;
    for (int i = 0; i < session->message_count && first == NULL; i++)
        if (session->messages[i].from_user) first = session->messages[i].text;
    if (first == NULL) return;
    char base[sizeof(session->name) - 8], name[sizeof(session->name)];
    KC_SessionAutoName(first, session->repo, base, sizeof(base));
    if (strcmp(base, project) == 0) return;
    KC_AppFreeName(base, name, sizeof(name));
    KC_AppRenameSession(index, name);
}

// A ship with the name it got by itself takes the one of its work, once its
// Claude Code gives that work a title: the words as dictated say little
static void KC_AppNameByTitle(int index)
{
    KC_Session *session = &APP.sessions[index];
    if (session->summary[0] == '\0' || !KC_SessionAutoNamed(session)) return;
    char base[sizeof(session->name) - 8], name[sizeof(session->name)];
    KC_SessionNameFromTitle(session->summary, base, sizeof(base));
    if (base[0] == '\0' || strcasecmp(base, session->name) == 0) return;
    // Never a commander's name, nor another ship's: renamed only when it can be, quietly
    static const char *taken[] = { "commander", "comandante", "commandante" };
    for (size_t i = 0; i < sizeof(taken) / sizeof(taken[0]); i++) if (strcasecmp(base, taken[i]) == 0) return;
    snprintf(name, sizeof(name), "%s", base);
    for (int number = 2, i = 0; i < APP.session_count; i++) {
        if (i == index || strcasecmp(APP.sessions[i].name, name) != 0) continue;
        snprintf(name, sizeof(name), "%s %d", base, number++);
        i = -1;
    }
    if (strcmp(name, session->name) != 0) KC_AppRenameSession(index, name);
}

// A commander's `new <task>`: a ship on its project with that task. A full
// orbit makes room with the ships that are done. What stopped it, NULL if nothing
static const char *KC_AppOrderNew(int commander, const char *task)
{
    static char failed[200];
    if (task[0] == '\0') return "no task";
    if (strlen(task) >= sizeof(APP.sessions[0].prompt)) return "the task is too long";
    for (int i = 0; i < APP.session_count && KC_AppInOrbit() >= KC_MAX_ORBIT; i++)
        if (!APP.sessions[i].hangar) KC_AppPark(i, true);
    if (KC_AppInOrbit() >= KC_MAX_ORBIT) {
        snprintf(failed, sizeof(failed), "the orbit is full (%d ships) and none of them is done", KC_MAX_ORBIT);
        return failed;
    }
    char repo[KC_PATH_MAX];
    snprintf(repo, sizeof(repo), "%s", APP.sessions[commander].repo);
    if (KC_AppNewSession(repo, "", task)) return NULL;
    snprintf(failed, sizeof(failed), "%s", APP.status);
    return failed;
}

// A commander's orders, `hangar <ship>`, `launch <ship>`, `tell <id> <text>` or
// `new <task>`, a line each; what became of them goes to its fleet.md
static void KC_AppPollCommander(int index, double now)
{
    KC_Session *commander = &APP.sessions[index];
    if (now < commander->next_fleet) return;
    char text[2 * KC_OUTBOX_MAX];
    while (KC_SessionNextOrder(commander, text, sizeof(text))) {
        for (char *line = strtok(text, "\n"); line != NULL; line = strtok(NULL, "\n")) {
            char *order = KC_Trim(line);
            if (order[0] == '\0') continue;
            char *target = order + strcspn(order, " ");
            if (*target != '\0') *target++ = '\0';
            target = KC_Trim(target);
            bool hangar = strcasecmp(order, "hangar") == 0, tell = strcasecmp(order, "tell") == 0;
            if (strcasecmp(order, "new") == 0) {
                const char *failed = KC_AppOrderNew(index, target);
                commander = &APP.sessions[index];
                if (failed != NULL) KC_SessionOrderDone(commander, "FAILED new %.40s: %s", target, failed);
                else KC_SessionOrderDone(commander, "done: new %s (%.8s)", APP.sessions[APP.session_count - 1].name, APP.sessions[APP.session_count - 1].id);
                continue;
            }
            char *words = target + strcspn(target, " ");        // tell's instruction, after the id
            if (tell && *words != '\0') *words++ = '\0';
            int ship = KC_SessionFind(APP.sessions, APP.session_count, target);
            if (!hangar && !tell && strcasecmp(order, "launch") != 0) KC_SessionOrderDone(commander, "FAILED %.20s: not an order (hangar, launch, tell, new)", order);
            else if (ship < 0)      KC_SessionOrderDone(commander, "FAILED %s %.48s: no such ship, or more than one", order, target);
            else if (ship == index) KC_SessionOrderDone(commander, "FAILED %s %.48s: that is you", order, target);
            else {
                const char *failed = tell ? KC_AppTellShip(&APP.sessions[ship], KC_Trim(words))
                                   : KC_SpaceSetHangar(ship, hangar) ? NULL : "the orbit is full";
                if (failed != NULL) KC_SessionOrderDone(commander, "FAILED %s %s: %s", order, APP.sessions[ship].name, failed);
                else KC_SessionOrderDone(commander, "done: %s %s", order, APP.sessions[ship].name);
            }
        }
    }
    commander->next_fleet = now + KC_FLEET_S;
    KC_SessionWriteFleet(commander, APP.sessions, APP.session_count);
}

// Its Integrate, on or off; its Claude Code is told by its hook
void KC_AppSetIntegrate(int index, bool integrate)
{
    if (index < 0 || index >= APP.session_count || !KC_SessionCanIntegrate(&APP.sessions[index])) return;
    KC_Session *session = &APP.sessions[index];
    session->integrate  = integrate;
    session->dirty      = true;
    if (!KC_SessionTellIntegrate(session)) KC_AppStatus(true, "%s: its Claude Code could not be told", session->name);
    else KC_AppStatus(false, "%s: %s; it is told %s", session->name,
        integrate ? "it integrates its finished work" : "its work stays on its branch",
        KC_AppShipBusy(session) ? "at its next step" : "with its next instruction");
}

// The session's cockpit: its directory is the open project; Claude Code
// resumes if it was not running
void KC_AppEnterSession(int index)
{
    if (index < 0 || index >= APP.session_count) return;
    KC_Session *session = &APP.sessions[index];
    APP.session = index;
    if (session->state == EKC_Ship_Dormant) KC_AppStartClaude(session);
    if ((!APP.project_open || strcmp(APP.project, session->dir) != 0) && !session->setup.running && access(session->dir, F_OK) == 0)
        KC_AppOpenProject(session->dir);
}

// Into the ship's outbox: typed into Claude Code's prompt when it is ready
// (KC_AppPollSessions), kept until Claude Code says it arrived. A dormant
// ship's Claude Code starts. False, and nothing taken, while an earlier
// instruction is still on its way.
bool KC_AppSendToClaude(const char *text)
{
    KC_Session *session = KC_AppSession();
    if (session == NULL) return false;
    if (!KC_SessionOutboxPut(session, text)) {
        KC_AppStatus(true, "%s: the last instruction has not arrived yet", session->name);
        return false;
    }
    if (session->state == EKC_Ship_Dormant) KC_AppStartClaude(session);
    if (session->hangar) KC_AppLaunchToWork(APP.session);
    return true;
}

// Claude Code's permission prompt: Enter takes its first choice (yes), Esc
// refuses
void KC_AppAnswerPermission(bool allow)
{
    KC_Session *session = KC_AppSession();
    if (session == NULL || session->term < 0 || !APP.terms[session->term].running) return;
    KC_TermKey(&APP.terms[session->term], allow ? VTERM_KEY_ENTER : VTERM_KEY_ESCAPE, VTERM_MOD_NONE);
    session->state = allow ? EKC_Ship_Working : EKC_Ship_Waiting;
    session->permission[0] = '\0';
    session->question = false;
    KC_AppStatus(false, allow ? "Authorized" : "Refused");
}

static void KC_AppPollSessions(double now)
{
    bool dirty = false;
    for (int i = 0; i < APP.session_count; i++) {
        KC_Session *session = &APP.sessions[i];
        EKC_Ship was = session->state;
        const char *heard = session->message_count > 0 ? session->messages[session->message_count - 1].text : NULL;
        KC_SessionPoll(session, now);
        if (session->message_count > 0 && session->messages[session->message_count - 1].text != heard) KC_AppNameByWork(i);     // A new one: the oldest go when full
        KC_AppNameByTitle(i);
        // A turn begun in the hangar, however it was spoken to: what works
        // is in the orbit. Sent there while it works, it stays until its next turn
        if (session->hangar && session->state == EKC_Ship_Working && was != EKC_Ship_Working && was != EKC_Ship_Permission)
            KC_AppLaunchToWork(i);
        if (session->state == EKC_Ship_Launching && session->term < 0 && !session->setup.running) KC_AppStartClaude(session);
        if (session->term >= 0 && !APP.terms[session->term].running
            && session->state != EKC_Ship_Dormant && session->state != EKC_Ship_Failed) {
            session->state = EKC_Ship_Dormant;
            session->permission[0] = '\0';
            session->question = false;
            snprintf(session->activity, sizeof(session->activity), "Claude Code exited (%d)", APP.terms[session->term].exit_status);
        }
        // The instruction on its way: typed as a paste, Enter apart, so
        // Claude Code never takes the Enter as part of the text
        bool running = session->term >= 0 && APP.terms[session->term].running;
        EKC_Outbox before = session->outbox_state;
        switch (KC_SessionOutboxStep(session, running, now)) {
        case EKC_OutboxStep_Type:   KC_TermPaste(&APP.terms[session->term], session->outbox); break;
        case EKC_OutboxStep_Enter:  KC_TermKey(&APP.terms[session->term], VTERM_KEY_ENTER, VTERM_MOD_NONE); break;
        default: break;
        }
        if (session->outbox_state == EKC_Outbox_Failed && before != EKC_Outbox_Failed)
            KC_AppStatus(true, "%s: Claude Code did not take the instruction; it is kept in the cockpit", session->name);
        // The selected ship's directory, once its worktree exists
        if (i == APP.session && (!APP.project_open || strcmp(APP.project, session->dir) != 0)
            && !session->setup.running && session->state != EKC_Ship_Failed && access(session->dir, F_OK) == 0)
            KC_AppOpenProject(session->dir);
        // Its answer is read once its cockpit is in sight
        if (session->unread && KC_SpaceCockpitShown(i)) { session->unread = false; session->dirty = true; }
        if (session->commander) KC_AppPollCommander(i, now);
        session = &APP.sessions[i];
        KC_AppPark(i, false);
        KC_AppWakeAfterLimit(session);
        dirty |= session->dirty;
    }
    if (dirty && now >= APP.next_sessions_save) {
        APP.next_sessions_save = now + KC_SAVE_SESSIONS_S;
        KC_AppSaveSessions();
    }
}
// < SESSIONS

// > HANDOVER
// A restart starts another executable in this same process: the terminals'
// processes stay its children and their PTYs stay open, so Claude Code does not
// notice. What the next one needs goes in the `handover` file of the
// configuration: the ships first, then the terminals. The file outlives both:
// when the next one does not get to run, the one after it finds which turns
// were cut, and they go on.
static bool KC_AppHandoverPath(char *out, size_t size)
{
    return KC_ConfigPath("handover", out, size);
}

bool KC_AppHandOver(void)
{
    char path[KC_PATH_MAX], temporary[KC_PATH_MAX + 8];
    if (!KC_AppTakesOver(APP.executable) || !KC_AppHandoverPath(path, sizeof(path))) return false;
    snprintf(temporary, sizeof(temporary), "%s.new", path);
    int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    FILE *file = fd >= 0 ? fdopen(fd, "wb") : NULL;
    if (file == NULL) { if (fd >= 0) close(fd); return false; }
    double now = GetTime();
    bool ok = true;
    fprintf(file, "%s %d\n", KC_HANDOVER, (int)getpid());
    for (int i = 0; i < APP.session_count; i++) {
        const KC_Session *session = &APP.sessions[i];
        if (session->term < 0) continue;
        fprintf(file, "ship %s %d %d %d %d %d %.3f %.3f %.3f\n", session->id, session->term, (int)session->state, session->claude_ready,
            (int)session->outbox_state, session->outbox_enters, now - session->claude_since, now - session->outbox_time,
            session->last_event > 0 ? now - session->last_event : -1.0);
        fprintf(file, "activity %.*s\npermission %.*s\n", (int)strcspn(session->activity, "\n"), session->activity,
            (int)strcspn(session->permission, "\n"), session->permission);
        if (session->question) fputs("question\n", file);
    }
    for (int i = 0; i < KC_MAX_TERMS && ok; i++) {
        if (!APP.term_used[i]) continue;
        double end = APP.term_ended[i] > 0 ? APP.term_ended[i] : now;
        fprintf(file, "slot %d %llu %d %u %d %.3f\n", i, (unsigned long long)APP.term_owner[i], APP.term_command[i], APP.term_seq[i],
            APP.term_ended[i] > 0, end - APP.term_started[i]);
        ok = KC_TermSave(&APP.terms[i], file);
    }
    fputs("handover end\n", file);
    ok = !ferror(file) && ok;
    ok = fclose(file) == 0 && ok;
    ok = ok && rename(temporary, path) == 0;
    if (!ok) unlink(temporary);
    return ok;
}

void KC_AppInterrupted(void)
{
    for (int i = 0; i < APP.session_count; i++)
        if (KC_AppShipBusy(&APP.sessions[i])) KC_SessionOutboxPut(&APP.sessions[i], KC_SESSION_GO_ON);
}

typedef struct {
    char            id[sizeof(((KC_Session *)0)->id)];
    char            activity[160], permission[200];
    int             term, state, ready, outbox, enters;
    bool            question;
    double          since, outbox_time, event;
} KC_HandoverShip;

// The ships of the file, up to the terminals; how many
static int KC_AppHandoverShips(FILE *file, KC_HandoverShip *ships, char *line, int size)
{
    int count = 0;
    while (fgets(line, size, file) != NULL && strncmp(line, "slot ", 5) != 0 && strncmp(line, "handover ", 9) != 0) {
        line[strcspn(line, "\n")] = '\0';
        KC_HandoverShip ship = { 0 };
        if (count < KC_MAX_SESSIONS && sscanf(line, "ship %39s %d %d %d %d %d %lf %lf %lf", ship.id, &ship.term, &ship.state, &ship.ready,
                &ship.outbox, &ship.enters, &ship.since, &ship.outbox_time, &ship.event) == 9) ships[count++] = ship;
        else if (count > 0 && strncmp(line, "activity ", 9) == 0)
            snprintf(ships[count - 1].activity, sizeof(ships[0].activity), "%s", line + 9);
        else if (count > 0 && strncmp(line, "permission ", 11) == 0)
            snprintf(ships[count - 1].permission, sizeof(ships[0].permission), "%s", line + 11);
        else if (count > 0 && strcmp(line, "question") == 0)
            ships[count - 1].question = true;
    }
    return count;
}

// `line` is the first "slot"; false if anything is not as it says
static bool KC_AppHandoverTerms(FILE *file, char *line, int size)
{
    do {
        int slot, command, ended;
        unsigned sequence;
        unsigned long long owner;
        double seconds;
        if (strcmp(line, "handover end\n") == 0) return true;
        if (sscanf(line, "slot %d %llu %d %u %d %lf", &slot, &owner, &command, &sequence, &ended, &seconds) != 6
            || slot < 0 || slot >= KC_MAX_TERMS || APP.term_used[slot] || command < -1 || command >= EKC_Cmd_Count) return false;
        if (!KC_TermRestore(&APP.terms[slot], file)) return false;
        double now = GetTime();
        if (APP.terms[slot].stop_time > 0) APP.terms[slot].stop_time = now > 0 ? now : 1e-6;
        APP.term_used[slot]     = true;
        APP.term_owner[slot]    = owner;
        APP.term_command[slot]  = command;
        APP.term_seq[slot]      = sequence;
        APP.term_started[slot]  = now - seconds;
        APP.term_ended[slot]    = ended ? (now > 0 ? now : 1e-6) : 0;
        APP.term_view[slot]     = 0;
        APP.term_sb_seen[slot]  = APP.terms[slot].sb_count;
        if (sequence > APP.term_next_seq) APP.term_next_seq = sequence;
    } while (fgets(line, size, file) != NULL);
    return false;
}

int KC_AppTakeOver(void)
{
    static KC_HandoverShip ships[KC_MAX_SESSIONS];
    char path[KC_PATH_MAX], line[512];
    int version = 0, pid = 0, taken = 0;
    if (!KC_AppHandoverPath(path, sizeof(path))) return 0;
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    bool ours = fgets(line, sizeof(line), file) != NULL && sscanf(line, "KC-HANDOVER %d %d", &version, &pid) == 2 && pid == (int)getpid();
    if (pid > 1 && !ours && kill(pid, 0) == 0) { fclose(file); return 0; }     // Another IDE's, restarting now
    APP.handover_read = true;
    int count = KC_AppHandoverShips(file, ships, line, sizeof(line));
    char expected[32];
    snprintf(expected, sizeof(expected), "KC-HANDOVER %d", version);
    bool ok = ours && strcmp(expected, KC_HANDOVER) == 0 && KC_AppHandoverTerms(file, line, sizeof(line));
    fclose(file);
    if (!ok) {
        KC_AppCloseAllTerminals();
        // The PTYs nobody reads now: their processes get a hangup
        for (int fd = 3; ours && fd < 4096; fd++)
            if (KC_TermIsMaster(fd)) close(fd);
    }
    double now = GetTime();
    for (int i = 0; i < count; i++) {
        int index = KC_SessionFind(APP.sessions, APP.session_count, ships[i].id);
        if (index < 0) continue;
        KC_Session *session     = &APP.sessions[index];
        const KC_HandoverShip *ship = &ships[i];
        if (!ok) {
            // Cut in the middle of a turn: it goes on from its conversation
            if (ship->state != EKC_Ship_Working && ship->state != EKC_Ship_Permission) continue;
            KC_SessionOutboxPut(session, KC_SESSION_GO_ON);
            KC_AppStartClaude(session);
            continue;
        }
        if (ship->term < 0 || ship->term >= KC_MAX_TERMS || !APP.term_used[ship->term] || ship->state < 0 || ship->state >= EKC_Ship_Count) continue;
        session->term           = ship->term;
        session->state          = (EKC_Ship)ship->state;
        session->claude_ready   = ship->ready != 0;
        KC_SessionTellIntegrate(session);       // The version that started it may not have
        session->claude_since   = now - ship->since;
        session->last_event     = ship->event >= 0 ? now - ship->event : 0;
        snprintf(session->activity, sizeof(session->activity), "%s", ship->activity);
        snprintf(session->permission, sizeof(session->permission), "%s", ship->permission);
        session->question       = ship->question && session->state == EKC_Ship_Permission;
        if (session->outbox[0] != '\0' && ship->outbox > EKC_Outbox_Empty && ship->outbox <= EKC_Outbox_Failed) {
            session->outbox_state   = (EKC_Outbox)ship->outbox;
            session->outbox_enters  = ship->enters;
            session->outbox_time    = now - ship->outbox_time;
        }
    }
    for (int i = 0; i < KC_MAX_TERMS; i++) taken += ok && APP.term_used[i] && APP.terms[i].running;
    KC_AppListTerminals();
    return taken;
}

void KC_AppHandoverDone(void)
{
    char path[KC_PATH_MAX];
    if (APP.handover_read && KC_AppHandoverPath(path, sizeof(path))) unlink(path);
    APP.handover_read = false;
}
// < HANDOVER

// > POLL
void KC_AppDiskChange(int index, EGUI_DocDisk disk)
{
    if (index < 0 || index >= APP.doc_count) return;
    const char *name = KC_Basename(APP.docs[index].path);
    switch (disk) {
    case EGUI_DocDisk_Reloaded: KC_AppStatus(false, "Reloaded %s: changed on disk (Ctrl+Z restores yours)", name); break;
    case EGUI_DocDisk_Conflict: KC_AppStatus(true, "%s changed on disk and has unsaved changes", name); break;
    case EGUI_DocDisk_Deleted:  KC_AppStatus(true, "%s was deleted on disk", name); break;
    default: break;
    }
}

// A command that ended: its time, and a status line if it is the open project's
static void KC_AppPollCommands(double now)
{
    for (int slot = 0; slot < KC_MAX_TERMS; slot++) {
        if (!APP.term_used[slot] || APP.term_command[slot] < 0 || APP.term_ended[slot] > 0 || APP.terms[slot].running) continue;
        APP.term_ended[slot] = now;
        if (APP.term_owner[slot] != APP.owner) continue;
        const char *name    = KC_CommandName((EKC_Cmd)APP.term_command[slot]);
        double seconds      = now - APP.term_started[slot];
        int status          = APP.terms[slot].exit_status;
        if (APP.command_active && APP.term_command[slot] == (int)APP.last_command) APP.command_ended = now;
        if (status == 0) KC_AppStatus(false, "%s finished OK in %.1f s", name, seconds);
        else KC_AppStatus(true, "%s FAILED: exit %d after %.1f s", name, status, seconds);
    }
}

// > BACKLOG
bool KC_AppBacklogAdd(const char *repo, const char *text)
{
    if (!KC_BacklogAdd(&APP.backlog, repo, text)) {
        KC_AppStatus(true, repo[0] ? "The task is empty, or the list is full" : "Choose a project for the task first");
        return false;
    }
    KC_BacklogSave(&APP.backlog);
    return true;
}

bool KC_AppBacklogLaunch(const char *repo, int index)
{
    KC_BacklogProject *project = KC_BacklogProjectOf(&APP.backlog, repo, false);
    if (project == NULL || index < 0 || index >= project->count) return false;
    if (!KC_AppNewSession(repo, "", project->tasks[index])) return false;
    KC_BacklogTake(&APP.backlog, repo, index, NULL, 0);
    KC_BacklogSave(&APP.backlog);
    return true;
}

// While the plan has room, a free ship of the project gets its next task, as
// an instruction to its Claude Code: one at a time, it is busy with it after
static void KC_AppPollBacklog(double now)
{
    if (now < APP.next_backlog) return;
    APP.next_backlog = now + 1;
    if (!KC_BacklogPlanRoom(KC_BacklogPlan(APP.sessions, APP.session_count), (long)time(NULL))) return;
    for (int i = 0; i < APP.backlog.count; i++) {
        KC_BacklogProject *project = &APP.backlog.projects[i];
        if (project->manual || project->count == 0) continue;
        int ship = KC_BacklogFreeShip(APP.sessions, APP.session_count, project->repo);
        if (ship < 0) continue;
        KC_Session *session = &APP.sessions[ship];
        if (!KC_SessionOutboxPut(session, project->tasks[0])) continue;
        session->dirty = true;
        KC_AppStatus(false, "%s takes the next task: %.60s", session->name, project->tasks[0]);
        KC_BacklogTake(&APP.backlog, project->repo, 0, NULL, 0);
        KC_BacklogSave(&APP.backlog);
    }
}
// < BACKLOG

void KC_AppPoll(double now)
{
    for (int i = 0; i < KC_MAX_TERMS; i++) {
        if (!APP.term_used[i]) continue;
        uint64_t before = APP.terms[i].output_bytes;
        KC_TermPoll(&APP.terms[i], now);
        if (APP.terms[i].output_bytes != before) APP.last_activity = now;
    }
    KC_AppPollCommands(now);
    KC_AppPollSessions(now);
    KC_AppPollBacklog(now);
    KC_AppPollRestart();
    if (!APP.project_open) return;
    if (now >= APP.next_disk_poll) {
        APP.next_disk_poll = now + KC_DISK_POLL_S;
        for (int i = 0; i < APP.doc_count; i++) {
            APP.docs[i].disk_polled = now;      // GUI_FileEditor need not check it again
            KC_AppDiskChange(i, GUI_DocPollDisk(&APP.docs[i]));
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
