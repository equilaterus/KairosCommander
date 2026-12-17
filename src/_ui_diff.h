#pragma once
// > MODULE: UI DIFF
// The Diff window: what the selected session changed in its worktree,
// `git diff HEAD` and the files git does not track yet, read from a child
// process without blocking and shown with the editor's colors.
#include "_ui_project.h"

// > INDEX
void    KC_DiffContents(GUI_Window *window);
void    KC_DiffRefresh(void);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

static struct {
    KC_Proc     proc;
    char        *text;          // The last diff read
    char        dir[KC_PATH_MAX];
    float       scroll;
    int         lines;
} KC_DIFF = { .proc = { .pid = -1, .fd = -1 } };

void KC_DiffRefresh(void)
{
    if (!APP.project_open || KC_DIFF.proc.running) return;
    char *argv[] = { "sh", "-c",
        "git -c color.ui=never diff HEAD --stat && echo && git -c color.ui=never diff HEAD && "
        "git ls-files --others --exclude-standard | sed 's/^/new file: /'", NULL };
    snprintf(KC_DIFF.dir, sizeof(KC_DIFF.dir), "%s", APP.project);
    KC_ProcStart(&KC_DIFF.proc, APP.project, argv);
}

static Color KC_DiffColor(const char *line)
{
    if (strncmp(line, "+++", 3) == 0 || strncmp(line, "---", 3) == 0) return (Color){ 200, 190, 150, 255 };
    if (strncmp(line, "diff ", 5) == 0 || strncmp(line, "index ", 6) == 0) return KC_COLOR_NUMBER;
    if (strncmp(line, "new file: ", 10) == 0) return KC_COLOR_CARET;
    if (line[0] == '+') return (Color){ 120, 200, 110, 255 };
    if (line[0] == '-') return (Color){ 230, 100, 90, 255 };
    if (line[0] == '@') return KC_COLOR_DIR;
    return KC_COLOR_TEXT;
}

void KC_DiffContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    if (KC_DIFF.proc.running && KC_ProcPoll(&KC_DIFF.proc)) {
        free(KC_DIFF.text);
        KC_DIFF.text = KC_DIFF.proc.out;
        KC_DIFF.proc.out = NULL;
        KC_ProcFree(&KC_DIFF.proc);
        KC_DIFF.lines = 0;
        for (const char *p = KC_DIFF.text; p != NULL && *p; p++) KC_DIFF.lines += *p == '\n';
    }
    if (APP.project_open && strcmp(KC_DIFF.dir, APP.project) != 0) KC_DiffRefresh();
    GUI_GridForCols(6, KC_ROW_H);
    GUI_Text(GUI_MakeBox(GUI_GridNextXn(5)), APP.project_open ? TextFormat("git diff HEAD in %s", APP.project) : "No ship selected");
    if (GUI_Button(GUI_MakeBoxColor(GUI_GridNextX(), EGUI_ThemeColor_Green), KC_DIFF.proc.running ? "Reading..." : "Refresh", NULL))
        KC_DiffRefresh();
    GUI_GridForXY(0, -60, 0);
    Rectangle area = GUI_GridNextY();
    float ch = APP.mono.ch;
    GUI_BASE_CONTROL_FOCUSED(&KC_DIFF, area, "Diff", "git diff", ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable; (void)is_focused; (void)just_focused;
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        KC_DIFF.scroll -= GetMouseWheelMove() * ch * 3;
    }
    float content = (float)(KC_DIFF.lines + 1) * ch;
    KC_DIFF.scroll = Clamp(KC_DIFF.scroll, 0, fmaxf(0, content - area.height + 8));
    GUI_BeginControlScissor();
        DrawRectangleRec(area, KC_COLOR_TERM_BG);
        const char *line = KC_DIFF.text != NULL && KC_DIFF.text[0] ? KC_DIFF.text : "(no changes)";
        int first = (int)(KC_DIFF.scroll / ch);
        for (int i = 0; line != NULL && *line; i++) {
            const char *end = strchr(line, '\n');
            float y = area.y + 4 + i * ch - KC_DIFF.scroll;
            if (i >= first && y < area.y + area.height) {
                char text[1024];
                snprintf(text, sizeof(text), "%.*s", end ? (int)(end - line) : (int)strlen(line), line);
                KC_MonoText(&APP.mono, text, area.x + 6, y, area.x + area.width - KC_SCROLLBAR_W, KC_DiffColor(text));
            }
            if (y > area.y + area.height) break;
            line = end ? end + 1 : NULL;
        }
        KC_DrawScrollbar((Rectangle){ area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height },
            KC_DIFF.scroll, content, area.height, true);
    EndScissorMode();
}
#endif
// < MODULE: UI DIFF
