#pragma once
// > MODULE: SCRIPT
// Drives the real application from the KC_SCRIPT environment variable, for
// checks without a person at the keyboard (run/check-gui.sh): commands
// separated by ';', run one after the other while the IDE keeps running.
//
//   wait 2            seconds
//   shot /tmp/a.png   screenshot of the window
//   open src/main.c   a file, relative to the project
//   type text         into the selected document
//   save              the selected document
//   shell | claude [args]
//   line text         text and Enter to the selected terminal
//   tab title         select the first terminal with that title
//   sh command        an outside process (as Claude Code editing files)
//   key enter|up|down|esc|tab|space|ctrl-c
//   build | run | test | stop | dock | float <window> | quit
//   run dev                  Project > Run dev
//   restart [N]              File > Build and restart, or ship N's version (synced and built first); the commands after it run in the new one
//   layout                   Options > Reset layout
//   tasks text               the selected ship's tasks.md (\n: a new line)
//   hide                     every window minimized
//   minimize editor|terminal|orbit|N   as its menu's Minimize: into the tray at the bottom (N: ship N's cockpit)
//   ship dir|name|prompt    a new session (a ship) on a project
//   cockpit N | orbital      ship N's cockpit window (from 1); every cockpit away
//   rename [name]            the selected ship; without a name, its dialog
//   maximize N               ship N's cockpit filling the screen
//   screen claude|chat       the selected cockpit's main monitor
//   button BUILD|...|HANGAR  a button of the selected ship's cockpit
//   integrate on|off         the selected ship's Integrate
//   menu file|recent|options|project a menu of the menu bar, open (recent: its window)
//   project dir              File > Recent > Open another..., with that one
//   rules agents|structure|tests|base|commander [y]   the Instructions window; y: scrolled, in pixels
//   image N                  the selected ship's N-th image, in the image window
//   commander [status|clean] the Orbit's buttons: launches it, or its cockpit
//   files                    the Project window's Files tab (Home at the start)
//   git [N]                  the Project window's Git tab; N: its N-th commit in the Diff window, 0 what is not committed
//   hangar N | launch N      ship N to the hangar, or back in orbit
//   view active|hangar|stats|tasks [y]   the orbit window's tab; y: the hangar's list scrolled, in pixels
//   backlog text             a task kept in the Tasks tab's project (\n: a new line)
//   front                    the orbit window in front
//   talk [ship|tasks]        New ship's Talk, or its Stop; ship: the selected cockpit's; tasks: the Tasks tab's
//   input text               the selected cockpit's field (\n: a new line)
//   say text                 an instruction to the ship's Claude Code
//   event {json}             a hook event, as Claude Code would send it
//   status {json}            its status line's JSON (the context window, the plan's limits)
//   move x y                 the mouse, in screen pixels
//   fullscreen               Options > Fullscreen
//
// A scripted run never opens a window on the desktop (it would take the
// focus): it starts again in a headless gamescope, unless it is in one
// already. KC_VISIBLE=1 shows it.
#include "_ui_desk.h"

// > INDEX
void    KC_ScriptStep(double now);
bool    KC_ScriptHeadless(char **argv);    // First thing in main; false: no gamescope, do not start
const char *KC_ScriptRest(void);    // The commands not run yet, NULL without any

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

bool KC_ScriptHeadless(char **argv)
{
    const char *script = getenv("KC_SCRIPT"), *visible = getenv("KC_VISIBLE");
    if (script == NULL || script[0] == '\0' || (visible != NULL && visible[0] != '\0')) return true;
    if (getenv("GAMESCOPE_WAYLAND_DISPLAY") != NULL) return true;
    KC_Settings settings;
    KC_SettingsLoad(&settings);
    char width[16], height[16], self[KC_PATH_MAX];
    snprintf(width, sizeof(width), "%d", settings.width);
    snprintf(height, sizeof(height), "%d", settings.height);
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    if (length <= 0) return false;
    self[length] = '\0';
    char *args[32] = { "gamescope", "--backend", "headless", "-W", width, "-H", height, "--", self };
    int count = 9;
    for (int i = 1; argv[0] != NULL && argv[i] != NULL && count < 31; i++) args[count++] = argv[i];
    execvp(args[0], args);
    fprintf(stderr, "KC_SCRIPT runs without a window in gamescope, which is missing (KC_VISIBLE=1 shows the window)\n");
    return false;
}

static void KC_ScriptShot(const char *path)
{
    Image image = LoadImageFromScreen();
    ExportImage(image, path);
    UnloadImage(image);
}

static void KC_ScriptKey(const char *name)
{
    KC_Terminal *term = KC_AppSelectedTerminal();
    if (term == NULL) return;
    if (strcmp(name, "enter") == 0)       KC_TermKey(term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
    else if (strcmp(name, "up") == 0)     KC_TermKey(term, VTERM_KEY_UP, VTERM_MOD_NONE);
    else if (strcmp(name, "down") == 0)   KC_TermKey(term, VTERM_KEY_DOWN, VTERM_MOD_NONE);
    else if (strcmp(name, "esc") == 0)    KC_TermKey(term, VTERM_KEY_ESCAPE, VTERM_MOD_NONE);
    else if (strcmp(name, "tab") == 0)    KC_TermKey(term, VTERM_KEY_TAB, VTERM_MOD_NONE);
    else if (strcmp(name, "space") == 0)  KC_TermChar(term, ' ', VTERM_MOD_NONE);
    else if (strcmp(name, "ctrl-c") == 0) KC_TermChar(term, 'c', VTERM_MOD_CTRL);
}

static void KC_ScriptRun(char *command)
{
    char *argument = strchr(command, ' ');
    if (argument != NULL) *argument++ = '\0';
    else argument = "";
    KC_Terminal *term = KC_AppSelectedTerminal();
    fprintf(stderr, "KC_SCRIPT %s %s\n", command, argument);

    if (strcmp(command, "shot") == 0)           KC_ScriptShot(argument);
    else if (strcmp(command, "open") == 0) {
        char path[KC_PATH_MAX * 2];
        snprintf(path, sizeof(path), "%s/%s", APP.project, argument);
        KC_AppOpenFile(path, 0);
    }
    else if (strcmp(command, "type") == 0 && APP.doc_selected >= 0) GUI_DocInsert(&APP.docs[APP.doc_selected], argument);
    else if (strcmp(command, "save") == 0)      KC_AppSaveDoc(APP.doc_selected);
    else if (strcmp(command, "shell") == 0)     KC_AppNewTerminal("shell", NULL);
    else if (strcmp(command, "claude") == 0)    KC_TerminalStartClaude(argument[0] ? argument : NULL);
    else if (strcmp(command, "line") == 0 && term != NULL) {
        KC_TermPaste(term, argument);
        KC_TermKey(term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
    }
    else if (strcmp(command, "key") == 0)       KC_ScriptKey(argument);
    else if (strcmp(command, "tab") == 0) {
        for (int i = 0; i < APP.term_count; i++)
            if (strcmp(APP.terms[APP.term_order[i]].title, argument) == 0) { APP.term_selected = i; break; }
    }
    else if (strcmp(command, "sh") == 0) {
        if (system(argument) != 0) fprintf(stderr, "KC_SCRIPT sh failed\n");
    }
    else if (strcmp(command, "build") == 0)     KC_AppRunCommand(EKC_Cmd_Build);
    else if (strcmp(command, "run") == 0)       { if (strcmp(argument, "dev") == 0) KC_AppRunIntegrated(); else KC_AppRunCommand(EKC_Cmd_Run); }
    else if (strcmp(command, "test") == 0)      KC_AppRunCommand(EKC_Cmd_Test);
    else if (strcmp(command, "stop") == 0)      KC_AppStop();
    else if (strcmp(command, "dock") == 0)      KC_DeskDockAll();
    else if (strcmp(command, "layout") == 0)    KC_DeskResetLayout();
    else if (strcmp(command, "tasks") == 0 && KC_AppSession() != NULL) {
        char text[1024];
        size_t at = 0;
        for (const char *p = argument; *p && at + 1 < sizeof(text); p++) {
            if (p[0] == '\\' && p[1] == 'n') { text[at++] = '\n'; p++; }
            else text[at++] = *p;
        }
        text[at] = '\0';
        KC_SessionApplyTasks(KC_AppSession(), text);
    }
    else if (strcmp(command, "hangar") == 0)    KC_SpaceSetHangar(atoi(argument) - 1, true);
    else if (strcmp(command, "launch") == 0)    KC_SpaceSetHangar(atoi(argument) - 1, false);
    else if (strcmp(command, "input") == 0 && APP.session >= 0) {
        char *out = SPACE.cockpits[APP.session].input;
        size_t at = 0;
        for (const char *p = argument; *p && at + 1 < sizeof(SPACE.cockpits[0].input); p++) {
            if (p[0] == '\\' && p[1] == 'n') { out[at++] = '\n'; p++; }
            else out[at++] = *p;
        }
        out[at] = '\0';
    }
    else if (strcmp(command, "front") == 0)     { GUI_SetFocus(NULL); GUI_RestoreWindow(KC_ORBIT_ID); GUI_RaiseWindow(KC_ORBIT_ID); }
    else if (strcmp(command, "talk") == 0)      KC_SpaceTalk(strcmp(argument, "ship") == 0 && APP.session >= 0 ? APP.session : strcmp(argument, "tasks") == 0 ? KC_TALK_BACKLOG : KC_TALK_NEW_SHIP);
    else if (strcmp(command, "backlog") == 0) {
        char text[KC_BACKLOG_TEXT];
        size_t at = 0;
        for (const char *p = argument; *p && at + 1 < sizeof(text); p++) {
            if (p[0] == '\\' && p[1] == 'n') { text[at++] = '\n'; p++; }
            else text[at++] = *p;
        }
        text[at] = '\0';
        KC_AppBacklogAdd(KC_BacklogRepo(), text);
    }
    else if (strcmp(command, "view") == 0)      { SPACE.orbit_tab = strncmp(argument, "hangar", 6) == 0 ? 1 : strncmp(argument, "stats", 5) == 0 ? 2 : strncmp(argument, "tasks", 5) == 0 ? 3 : 0; if (SPACE.orbit_tab == 1) SPACE.hangar_scroll = (float)atof(argument + 6); }
    else if (strcmp(command, "image") == 0)     KC_SpaceOpenImage(APP.session, atoi(argument) - 1);
    else if (strcmp(command, "menu") == 0 && strcmp(argument, "recent") == 0) KC_DeskOpenRecent();
    else if (strcmp(command, "menu") == 0) {
        KC_MenuRequest = strcmp(argument, "options") == 0 ? &KC_MenuOptionsOwner
                       : strcmp(argument, "project") == 0 ? &KC_MenuProjectOwner : &KC_MenuFileOwner;
    }
    else if (strcmp(command, "project") == 0)   KC_DeskShowProject(argument);
    else if (strcmp(command, "rules") == 0) {
        static const char *names[EKC_Rules_Count] = { "agents", "structure", "tests", "base", "commander" };
        for (int i = 0; i < EKC_Rules_Count; i++)
            if (strncmp(argument, names[i], strlen(names[i])) == 0) { KC_RulesOpen((EKC_Rules)i); KC_RULES.scroll = (float)atof(argument + strlen(names[i])); }
    }
    else if (strcmp(command, "float") == 0) {
        for (int i = 0; i < EKC_Win_Count; i++)
            if (strcasecmp(argument, KC_WIN_TITLES[i]) == 0) GUI_UndockWindow(KC_WIN_ID(i));
    }
    else if (strcmp(command, "hide") == 0) {
        for (int i = 0; i < GUI_MAX_OPEN_WINS; i++)
            if (GUI_CTX.state->window_s[i].id != 0) GUI_MinimizeWindow(GUI_CTX.state->window_s[i].id);
    }
    else if (strcmp(command, "minimize") == 0) {
        int id = strcasecmp(argument, "orbit") == 0 ? KC_ORBIT_ID : atoi(argument) > 0 ? KC_SHIP_WIN_ID(atoi(argument) - 1) : 0;
        for (int i = 0; i < EKC_Win_Count; i++)
            if (strcasecmp(argument, KC_WIN_TITLES[i]) == 0) id = KC_WIN_ID(i);
        KC_DeskMinimize(id);
    }
    else if (strcmp(command, "fullscreen") == 0) KC_DeskToggleFullscreen();
    else if (strcmp(command, "quit") == 0)      APP.quit = true;
    else if (strcmp(command, "restart") == 0)   { if (argument[0] != '\0') KC_AppRestartShip(atoi(argument) - 1); else KC_AppRestart(); }
    else if (strcmp(command, "ship") == 0) {
        char *name = strchr(argument, '|'), *prompt = NULL;
        if (name != NULL) { *name++ = '\0'; prompt = strchr(name, '|'); }
        if (prompt != NULL) *prompt++ = '\0';
        // As its Launch button: the dialog goes away
        if (KC_AppNewSession(argument, name ? name : "", prompt ? prompt : "") && GUI_GetWindow(KC_NEW_SHIP_ID) != NULL) GUI_MinimizeWindow(KC_NEW_SHIP_ID);
    }
    else if (strcmp(command, "commander") == 0) KC_SpaceTalkCommander(strcmp(argument, "status") == 0 ? KC_COMMANDER_PROMPT : strcmp(argument, "clean") == 0 ? KC_COMMANDER_CLEAN : NULL);
    else if (strcmp(command, "files") == 0)     APP.project_tab = EKC_ProjectTab_Files;
    else if (strcmp(command, "git") == 0) {
        int commit = atoi(argument);
        APP.project_tab = EKC_ProjectTab_Git;
        if (argument[0] != '\0' && commit <= KC_GIT.log.count) KC_DiffShow(commit > 0 ? KC_GIT.log.commits[commit - 1].hash : "");
    }
    else if (strcmp(command, "rename") == 0)    { if (argument[0] != '\0') KC_AppRenameSession(APP.session, argument); else KC_SpaceOpenRename(APP.session); }
    else if (strcmp(command, "cockpit") == 0)   KC_SpaceOpenCockpit(atoi(argument) - 1);
    else if (strcmp(command, "screen") == 0 && APP.session >= 0) KC_SpaceSetScreen(APP.session, strcmp(argument, "chat") == 0 ? 1 : 2);
    else if (strcmp(command, "maximize") == 0) {
        KC_SpaceOpenCockpit(atoi(argument) - 1);
        GUI_MaximizeWindow(KC_SHIP_WIN_ID(atoi(argument) - 1));
    }
    else if (strcmp(command, "orbital") == 0) {
        for (int i = 0; i < APP.session_count; i++) KC_SpaceCloseCockpit(i);
    }
    else if (strcmp(command, "button") == 0) {
        for (int i = 0; i < EKC_Button_Count; i++)
            if (strcasecmp(argument, KC_BUTTON_LABELS[i]) == 0) KC_SpaceButton(APP.session, i);
    }
    else if (strcmp(command, "integrate") == 0) KC_AppSetIntegrate(APP.session, strcmp(argument, "off") != 0);
    else if (strcmp(command, "say") == 0)       KC_SpaceSend(argument);
    else if (strcmp(command, "event") == 0 && KC_AppSession() != NULL) KC_SessionApplyEvent(KC_AppSession(), argument);
    else if (strcmp(command, "status") == 0 && KC_AppSession() != NULL) KC_SessionApplyStatus(KC_AppSession(), argument);
    else if (strcmp(command, "move") == 0) {
        float x = 0, y = 0;
        sscanf(argument, "%f %f", &x, &y);
        SetMousePosition((int)x, (int)y);
    }
}

static const char *KC_SCRIPT_AT;

const char *KC_ScriptRest(void)
{
    return KC_SCRIPT_AT != NULL && *KC_SCRIPT_AT != '\0' ? KC_SCRIPT_AT : NULL;
}

// Runs the next command when the last wait is over
void KC_ScriptStep(double now)
{
    static double resume_at;
    if (APP.quit || APP.rebuild.running) return;    // The rest is for after the restart
    if (KC_SCRIPT_AT == NULL) KC_SCRIPT_AT = getenv("KC_SCRIPT");
    if (KC_SCRIPT_AT == NULL || *KC_SCRIPT_AT == '\0' || now < resume_at) return;
    const char *end = strchr(KC_SCRIPT_AT, ';');
    size_t length = end ? (size_t)(end - KC_SCRIPT_AT) : strlen(KC_SCRIPT_AT);
    char command[1024];
    snprintf(command, sizeof(command), "%.*s", (int)length, KC_SCRIPT_AT);
    KC_SCRIPT_AT = end ? end + 1 : KC_SCRIPT_AT + length;
    while (*KC_SCRIPT_AT == ' ') KC_SCRIPT_AT++;
    char *text = command;
    while (*text == ' ') text++;
    if (strncmp(text, "wait ", 5) == 0) resume_at = now + atof(text + 5);
    else if (*text != '\0') KC_ScriptRun(text);
}
#endif
// < MODULE: SCRIPT
