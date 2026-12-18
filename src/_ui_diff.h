#pragma once
// > MODULE: UI DIFF
// What changed, read with _git.h: the Project window's Git tab (the branch,
// the work not committed and the commits, the branch's own first) and the
// Diff window, what one of them changed: its files at the left, the selected
// one's lines at the right, before and after, with the editor's highlighting.
// A cockpit's Diff is its ship's work: what its branch has and the one it
// goes to does not, or its last commit once it is there (KC_GIT_SHIP). That and
// what is not committed are read again while they show.
#include "_git.h"
#include "_ui_project.h"

// > INDEX
void    KC_GitContents(void);                   // The Git tab, in the Project window's grid
void    KC_DiffContents(GUI_Window *window);
void    KC_DiffShow(const char *hash);          // The window, with a commit, KC_GIT_SHIP or (empty) what is not committed

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

#define KC_DIFF_TAB         4                   // Columns
#define KC_DIFF_HIGHLIGHT   4096                // Bytes of a line; the rest in one color
#define KC_COLOR_ADDED      (Color){ 120, 200, 110, 255 }
#define KC_COLOR_DELETED    (Color){ 230, 100,  90, 255 }
#define KC_COLOR_ADD_BG     (Color){  34,  56,  40, 255 }
#define KC_COLOR_ADD_MARK   (Color){  44, 104,  60, 255 }
#define KC_COLOR_DEL_BG     (Color){  66,  38,  40, 255 }
#define KC_COLOR_DEL_MARK   (Color){ 128,  48,  52, 255 }
#define KC_COLOR_HUNK_BG    (Color){  38,  46,  60, 255 }

// The Git tab
static struct {
    KC_GitLog   log;
    char        dir[KC_PATH_MAX];
    double      next;
    float       scroll;
    Rectangle   area;
} KC_GIT = { .log.proc = { .pid = -1, .fd = -1 } };

// The Diff window
static struct {
    KC_Proc     proc;
    char        hash[65];       // Empty: what is not committed; or KC_GIT_SHIP
    char        dir[KC_PATH_MAX];
    bool        loaded;
    uint64_t    seen;           // KC_Hash of the output shown
    double      next;
    KC_GitDiff  diff;
    int         file;
    float       scroll, files_scroll;
    bool        dragging;       // The scrollbar
    // The rows of the selected file's lines, wrapped in so many columns
    int         rows, rows_file, rows_columns;
    Rectangle   area_files, area_lines;
} KC_DIFF = { .proc = { .pid = -1, .fd = -1 }, .rows_file = -1 };

// Text that ends in "..." when it does not fit
static void KC_DiffFit(const char *text, float x, float y, float max_x, Color tint)
{
    float width = 0;
    for (const char *p = text; *p != '\0';) { int size = 0; width += APP.mono.cw * KC_MonoWidth(GetCodepointNext(p, &size)); p += size; }
    if (x + width <= max_x) { KC_MonoText(&APP.mono, text, x, y, max_x, tint); return; }
    float end = KC_MonoText(&APP.mono, text, x, y, max_x - APP.mono.cw, tint);
    KC_MonoGlyph(&APP.mono, 0x2026, end, y, tint);
}

// > GIT TAB
// Where a commit is in the list, from its top; -1 is what is not committed
// and `count` the end
static float KC_GitRowY(int commit)
{
    float rh    = APP.mono.ch + 4, y = rh * 2.5f;
    int own     = KC_GIT.log.own;
    if (commit < 0) return y;
    y += rh * 2.5f;
    if (own > 0) y += rh;                       // Their title
    if (commit < own) return y + commit * rh * 2;
    return y + own * rh * 2 + (own > 0 ? rh * 0.5f : 0) + rh + (commit - own) * rh * 2;
}

static void KC_GitRefresh(void)
{
    KC_GitLog *log = &KC_GIT.log;
    if (strcmp(KC_GIT.dir, APP.project) != 0) {
        KC_GitLogFree(log);
        snprintf(KC_GIT.dir, sizeof(KC_GIT.dir), "%s", APP.project);
        KC_GIT.next     = 0;
        KC_GIT.scroll   = 0;
    }
    if (log->proc.running) KC_GitLogPoll(log);
    else if (GetTime() >= KC_GIT.next) {
        KC_GIT.next = GetTime() + KC_GIT_LOG_S;
        KC_GitLogStart(log, APP.project);
    }
}

void KC_GitContents(void)
{
    KC_GitRefresh();
    KC_GitLog *log = &KC_GIT.log;
    GUI_GridForXY(0, -60, 0);
    Rectangle area  = GUI_GridNextY();
    KC_GIT.area     = area;
    float cw = APP.mono.cw, rh = APP.mono.ch + 4, right = area.x + area.width - KC_SCROLLBAR_W - 4, left = area.x + cw;
    float content   = log->repository ? KC_GitRowY(log->count) + rh : 0;
    GUI_BASE_CONTROL_ACTIVATED(area, "Git", log->branch, ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        KC_GIT.scroll -= GetMouseWheelMove() * rh * 3;
    }
    KC_GIT.scroll   = Clamp(KC_GIT.scroll, 0, fmaxf(0, content - area.height));
    float top       = area.y - KC_GIT.scroll, mouse = GUI_CTX.temp->cursor_current.y;
    int hovered     = -2;
    for (int i = -1; is_cursor_over && log->repository && i < log->count; i++)
        if (mouse >= top + KC_GitRowY(i) && mouse < top + KC_GitRowY(i) + rh * 2) hovered = i;
    if (is_active && hovered >= -1) KC_DiffShow(hovered < 0 ? "" : log->commits[hovered].hash);

    GUI_Window *diff    = GUI_GetWindow(KC_DIFF_ID);
    bool shown          = diff != NULL && !diff->minimized && strcmp(KC_DIFF.dir, APP.project) == 0;
    int64_t now         = (int64_t)time(NULL);
    GUI_BeginControlScissor();
        DrawRectangleRec(area, KC_COLOR_BG);
        if (!log->repository) {
            KC_MonoText(&APP.mono, log->loaded ? "Not a git repository" : "Reading...", left, area.y + 4, right, KC_COLOR_NUMBER);
        } else {
            KC_MonoText(&APP.mono, "Branch", left, top + 4, right, KC_COLOR_NUMBER);
            KC_DiffFit(log->branch, left + cw * 7, top + 4, right, KC_COLOR_CARET);
            const char *remote = "Not on a remote";
            if (log->upstream[0] != '\0' && log->ahead + log->behind == 0) remote = TextFormat("Up to date with %s", log->upstream);
            else if (log->upstream[0] != '\0') remote = TextFormat("%d to push, %d to pull, %s", log->ahead, log->behind, log->upstream);
            KC_DiffFit(remote, left, top + 4 + rh, right, KC_COLOR_NUMBER);
            for (int i = -1; i < log->count; i++) {
                float y = top + KC_GitRowY(i);
                if (y > area.y + area.height) break;
                if (i == 0 && log->own > 0)
                    KC_DiffFit(strcmp(log->base, log->upstream) == 0 ? TextFormat("Not pushed (%d)", log->own) : TextFormat("Only in this branch (%d)", log->own),
                        left, y - rh + 2, right, KC_COLOR_DIR);
                if (i == log->own)
                    KC_DiffFit(log->base[0] != '\0' && strcmp(log->base, log->upstream) != 0 ? TextFormat("History of %s", log->base) : "History",
                        left, y - rh + 2, right, KC_COLOR_DIR);
                if (y + rh * 2 < area.y) continue;
                const KC_GitCommit *commit = i >= 0 ? &log->commits[i] : NULL;
                Rectangle row = { area.x, y, area.width - KC_SCROLLBAR_W, rh * 2 };
                bool selected = shown && strcmp(KC_DIFF.hash, commit != NULL ? commit->hash : "") == 0;
                Color dim = selected ? KC_COLOR_TEXT : KC_COLOR_NUMBER;
                if (selected) DrawRectangleRec(row, KC_COLOR_SELECT);
                else if (i == hovered) DrawRectangleRec(row, KC_COLOR_LINE);
                if (commit == NULL) {
                    KC_DiffFit("Uncommitted changes", left, y + 2, right, log->changes > 0 ? KC_COLOR_CARET : KC_COLOR_TEXT);
                    KC_DiffFit(log->changes > 0 ? TextFormat("%d file%s", log->changes, log->changes == 1 ? "" : "s") : "None", left, y + rh, right, dim);
                    continue;
                }
                char age[32];
                KC_GitAge(commit->time, now, age, sizeof(age));
                KC_DiffFit(commit->subject, left, y + 2, right, KC_COLOR_TEXT);
                KC_DiffFit(TextFormat("%.7s  %s  %s", commit->hash, age, commit->author), left, y + rh, right, dim);
            }
        }
        KC_DrawScrollbar((Rectangle){ area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height }, KC_GIT.scroll, content, area.height, true);
        DrawRectangleLinesEx(area, 1, KC_COLOR_SCROLL);
    EndScissorMode();
}
// < GIT TAB

// > DIFF READ
static void KC_DiffStart(void)
{
    KC_DIFF.next = GetTime() + KC_GIT_LOG_S;
    KC_GitDiffStart(&KC_DIFF.proc, APP.project, KC_DIFF.hash);
}

static void KC_DiffSelect(int file)
{
    KC_DIFF.file        = file;
    KC_DIFF.scroll      = 0;
    KC_DIFF.rows_file   = -1;
}

static void KC_DiffLoad(const char *hash)
{
    KC_ProcFree(&KC_DIFF.proc);
    KC_GitDiffFree(&KC_DIFF.diff);
    snprintf(KC_DIFF.hash, sizeof(KC_DIFF.hash), "%s", hash);
    snprintf(KC_DIFF.dir, sizeof(KC_DIFF.dir), "%s", APP.project);
    KC_DIFF.loaded          = false;
    KC_DIFF.files_scroll    = 0;
    KC_DiffSelect(0);
    if (APP.project_open) KC_DiffStart();
}

// The same file in sight after the changes are read again
static void KC_DiffPoll(void)
{
    if (strcmp(KC_DIFF.dir, APP.project) != 0) KC_DiffLoad(strcmp(KC_DIFF.hash, KC_GIT_SHIP) == 0 ? KC_GIT_SHIP : "");    // Another ship's: its changes
    if (!KC_DIFF.proc.running) {
        if (APP.project_open && (KC_DIFF.hash[0] == '\0' || strcmp(KC_DIFF.hash, KC_GIT_SHIP) == 0) && GetTime() >= KC_DIFF.next) KC_DiffStart();
        return;
    }
    if (!KC_ProcPoll(&KC_DIFF.proc)) return;
    char *text      = KC_DIFF.proc.out;
    KC_DIFF.proc.out = NULL;
    KC_ProcFree(&KC_DIFF.proc);
    uint64_t seen   = text != NULL ? KC_Hash(text, strlen(text)) : 0;
    if (KC_DIFF.loaded && seen == KC_DIFF.seen) { free(text); return; }
    char path[KC_PATH_MAX] = "";
    float scroll    = KC_DIFF.scroll;
    if (KC_DIFF.file < KC_DIFF.diff.file_count) snprintf(path, sizeof(path), "%s", KC_DIFF.diff.files[KC_DIFF.file].path);
    KC_GitDiffFree(&KC_DIFF.diff);
    KC_GitDiffParse(&KC_DIFF.diff, text);
    KC_DIFF.loaded  = true;
    KC_DIFF.seen    = seen;
    KC_DiffSelect(0);
    for (int i = 0; path[0] != '\0' && i < KC_DIFF.diff.file_count; i++)
        if (strcmp(KC_DIFF.diff.files[i].path, path) == 0) { KC_DiffSelect(i); KC_DIFF.scroll = scroll; }
}

void KC_DiffShow(const char *hash)
{
    KC_DiffLoad(hash);
    if (GUI_GetWindow(KC_DIFF_ID) == NULL) {
        // Beside the Project window, where the next commit is clicked
        float width = (float)GetScreenWidth(), height = (float)GetScreenHeight();
        GUI_WindowOpt opt   = GUI_MakeWindowOpt(KC_DIFF_ID, KC_DiffContents);
        GUI_Window *project = GUI_GetWindow(KC_WIN_ID(EKC_Win_Explorer));
        float right         = project != NULL && !project->minimized && project->shape.x > width * 0.5f ? project->shape.x - 8 : width * 0.9f;
        opt.title           = "Diff";
        opt.colors          = KC_LOOK_TITLE_DARK;
        opt.shape           = (Rectangle){ width * 0.02f, height * 0.08f, right - width * 0.02f, height * 0.8f };
        GUI_OpenWindowOpt(opt);
    }
    GUI_RestoreWindow(KC_DIFF_ID);
    GUI_RaiseWindow(KC_DIFF_ID);
}
// < DIFF READ

// > DIFF LINES
// Goes through a line wrapped in `columns`; draws it from x, y when `draw`.
// Returns the rows it takes
static int KC_DiffLine(const KC_GitLine *line, EGUI_Lang lang, int columns, bool draw, float x, float y, float min_y, float max_y)
{
    static unsigned char classes[KC_DIFF_HIGHLIGHT];
    int row = 0, column = 0, colored = line->length < KC_DIFF_HIGHLIGHT ? line->length : KC_DIFF_HIGHLIGHT;
    if (line->kind == '@' || line->kind == '\\') colored = 0;
    if (draw && colored > 0) GUI_HighlightLine(lang, line->text, colored, line->state, classes);
    Color plain = line->kind == '@' || line->kind == '\\' ? KC_COLOR_NUMBER : KC_COLOR_TEXT;
    Color mark  = line->kind == '+' ? KC_COLOR_ADD_MARK : KC_COLOR_DEL_MARK;
    for (int at = 0; at < line->length;) {
        int size = 0, codepoint = GetCodepointNext(line->text + at, &size);
        int cells = codepoint == '\t' ? KC_DIFF_TAB - column % KC_DIFF_TAB : KC_MonoWidth(codepoint);
        if (column > 0 && column + cells > columns) { row++; column = 0; }
        float row_y = y + row * APP.mono.ch;
        if (draw && row_y > max_y) break;
        if (draw && row_y + APP.mono.ch >= min_y) {
            float cell = x + column * APP.mono.cw;
            if (at >= line->mark_from && at < line->mark_to) DrawRectangleRec((Rectangle){ cell, row_y, cells * APP.mono.cw, APP.mono.ch }, mark);
            if (codepoint != '\t') KC_MonoGlyph(&APP.mono, codepoint, cell, row_y, at < colored ? GUI_SyntaxColor(classes[at], plain) : plain);
        }
        column += cells;
        at += size;
    }
    return row + 1;
}

// The first row of each line, and the highlighting it starts in: the lines
// before and the ones after go on their own
static void KC_DiffLayout(const KC_GitFile *file, int columns)
{
    if (KC_DIFF.rows_file == KC_DIFF.file && KC_DIFF.rows_columns == columns) return;
    EGUI_Lang lang = GUI_LangForPath(file->path);
    int rows = 0, before = 0, after = 0;
    for (int i = 0; i < file->count; i++) {
        KC_GitLine *line    = &KC_DIFF.diff.lines[file->first + i];
        int length          = line->length < KC_DIFF_HIGHLIGHT ? line->length : KC_DIFF_HIGHLIGHT;
        line->row           = rows;
        line->state         = line->kind == '-' ? before : after;
        rows += KC_DiffLine(line, lang, columns, false, 0, 0, 0, 0);
        if (line->kind == '@') before = after = 0;
        else if (line->kind != '\\') {
            int next = GUI_HighlightLine(lang, line->text, length, line->state, NULL);
            if (line->kind != '+') before = next;
            if (line->kind != '-') after = next;
        }
    }
    KC_DIFF.rows            = rows;
    KC_DIFF.rows_file       = KC_DIFF.file;
    KC_DIFF.rows_columns    = columns;
}

static void KC_DiffLines(Rectangle area)
{
    KC_DIFF.area_lines = area;
    const KC_GitDiff *diff  = &KC_DIFF.diff;
    const KC_GitFile *file  = KC_DIFF.file < diff->file_count ? &diff->files[KC_DIFF.file] : NULL;
    float cw = APP.mono.cw, ch = APP.mono.ch;
    int last = 0, digits = 3;
    if (file != NULL) {
        for (int i = file->count - 1; i >= 0 && i > file->count - 64; i--) last = (int)fmaxf((float)last, fmaxf((float)diff->lines[file->first + i].old_line, (float)diff->lines[file->first + i].new_line));
        while (last >= 1000) { digits++; last /= 10; }
    }
    float numbers   = (digits * 2 + 3) * cw, text_x = area.x + numbers + cw * 2;
    int columns     = (int)((area.x + area.width - KC_SCROLLBAR_W - text_x) / cw);
    if (columns < 8) columns = 8;
    if (file != NULL) KC_DiffLayout(file, columns);
    float content   = file != NULL ? KC_DIFF.rows * ch + 8 : 0, limit = fmaxf(0, content - area.height);

    GUI_BASE_CONTROL_FOCUSED(&KC_DIFF, area, "Diff", file != NULL ? file->path : "", ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    (void)is_activable;
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        KC_DIFF.scroll -= GetMouseWheelMove() * ch * 3;
    }
    if (is_focused) {
        if (KC_KeyRepeat(KEY_DOWN))         KC_DIFF.scroll += ch;
        if (KC_KeyRepeat(KEY_UP))           KC_DIFF.scroll -= ch;
        if (KC_KeyRepeat(KEY_PAGE_DOWN))    KC_DIFF.scroll += area.height - ch * 2;
        if (KC_KeyRepeat(KEY_PAGE_UP))      KC_DIFF.scroll -= area.height - ch * 2;
        if (IsKeyPressed(KEY_HOME))         KC_DIFF.scroll = 0;
        if (IsKeyPressed(KEY_END))          KC_DIFF.scroll = limit;
    }
    Vector2 mouse = GUI_CTX.temp->cursor_current;
    if (just_focused && mouse.x >= area.x + area.width - KC_SCROLLBAR_W) KC_DIFF.dragging = true;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) KC_DIFF.dragging = false;
    if (KC_DIFF.dragging) KC_DIFF.scroll = (mouse.y - area.y) / area.height * content - area.height / 2;
    KC_DIFF.scroll = Clamp(KC_DIFF.scroll, 0, limit);

    GUI_BeginInnerControlScissor(area, 0, 1);
        DrawRectangleRec(area, KC_COLOR_TERM_BG);
        const char *note = NULL;
        if (!KC_DIFF.loaded)            note = APP.project_open ? "Reading..." : "No ship selected";
        else if (file == NULL)          note = strcmp(KC_DIFF.hash, KC_GIT_SHIP) == 0 && diff->author[0] == '\0' ? "This ship has not changed anything yet"
                                             : KC_DIFF.hash[0] != '\0' ? "No files changed" : "No changes: everything is committed";
        else if (file->binary)          note = "A binary file: Open shows the one there is now";
        else if (file->count == 0)      note = file->state == 'R' ? "Renamed, its text is the same" : "No text changed (an empty file, or its permissions)";
        if (note != NULL) KC_MonoText(&APP.mono, note, area.x + cw, area.y + 6, area.x + area.width, KC_COLOR_NUMBER);
        EGUI_Lang lang  = file != NULL ? GUI_LangForPath(file->path) : EGUI_Lang_Text;
        float bottom    = area.y + area.height, end = area.x + area.width - KC_SCROLLBAR_W;
        for (int i = 0; file != NULL && i < file->count; i++) {
            const KC_GitLine *line = &diff->lines[file->first + i];
            int rows = (i + 1 < file->count ? diff->lines[file->first + i + 1].row : KC_DIFF.rows) - line->row;
            float y = area.y + 4 + line->row * ch - KC_DIFF.scroll;
            if (y > bottom) break;
            if (y + rows * ch < area.y) continue;
            bool added = line->kind == '+', deleted = line->kind == '-';
            if (added || deleted || line->kind == '@')
                DrawRectangleRec((Rectangle){ area.x, y, end - area.x, rows * ch }, added ? KC_COLOR_ADD_BG : deleted ? KC_COLOR_DEL_BG : KC_COLOR_HUNK_BG);
            if (line->old_line > 0) KC_MonoText(&APP.mono, TextFormat("%*d", digits, line->old_line), area.x + cw, y, end, deleted ? KC_COLOR_DELETED : KC_COLOR_NUMBER);
            if (line->new_line > 0) KC_MonoText(&APP.mono, TextFormat("%*d", digits, line->new_line), area.x + cw * (digits + 2), y, end, added ? KC_COLOR_ADDED : KC_COLOR_NUMBER);
            if (added || deleted) KC_MonoGlyph(&APP.mono, line->kind, text_x - cw * 1.5f, y, added ? KC_COLOR_ADDED : KC_COLOR_DELETED);
            KC_DiffLine(line, lang, columns, true, text_x, y, area.y, bottom);
        }
        DrawRectangleRec((Rectangle){ area.x + numbers, area.y, 1, area.height }, KC_COLOR_SCROLL);
        KC_DrawScrollbar((Rectangle){ end, area.y, KC_SCROLLBAR_W, area.height }, KC_DIFF.scroll, content, area.height, true);
    EndScissorMode();
}
// < DIFF LINES

// > DIFF WINDOW
static Color KC_DiffStateColor(char state)
{
    return state == 'A' ? KC_COLOR_ADDED : state == 'D' ? KC_COLOR_DELETED : state == 'R' ? KC_COLOR_DIR : KC_COLOR_CARET;
}

// The files: the state, the name, its directory and its lines
static void KC_DiffFiles(Rectangle area)
{
    KC_DIFF.area_files = area;
    const KC_GitDiff *diff = &KC_DIFF.diff;
    float cw = APP.mono.cw, rh = APP.mono.ch + 4, content = (diff->file_count + (diff->cut ? 1 : 0)) * rh * 2;
    GUI_BASE_CONTROL_ACTIVATED(area, "Files", "changed", ((GUI_Opt){ .colors = GUI_GetThemeColor(), .font = GUI_GetFont() }))
    if (is_cursor_over) {
        GUI_CTX.temp->window_wheel_child = true;
        KC_DIFF.files_scroll -= GetMouseWheelMove() * rh * 3;
    }
    KC_DIFF.files_scroll = Clamp(KC_DIFF.files_scroll, 0, fmaxf(0, content - area.height));
    int hovered = is_cursor_over ? (int)((GUI_CTX.temp->cursor_current.y - area.y + KC_DIFF.files_scroll) / (rh * 2)) : -1;
    if (is_active && hovered >= 0 && hovered < diff->file_count) KC_DiffSelect(hovered);
    GUI_BeginInnerControlScissor(area, 0, 1);
        DrawRectangleRec(area, KC_COLOR_BG);
        float right = area.x + area.width - KC_SCROLLBAR_W - 4;
        for (int i = (int)(KC_DIFF.files_scroll / (rh * 2)); i < diff->file_count; i++) {
            const KC_GitFile *file = &diff->files[i];
            float y = area.y + i * rh * 2 - KC_DIFF.files_scroll;
            if (y > area.y + area.height) break;
            if (i == KC_DIFF.file)  DrawRectangleRec((Rectangle){ area.x, y, area.width - KC_SCROLLBAR_W, rh * 2 }, KC_COLOR_SELECT);
            else if (i == hovered)  DrawRectangleRec((Rectangle){ area.x, y, area.width - KC_SCROLLBAR_W, rh * 2 }, KC_COLOR_LINE);
            KC_MonoGlyph(&APP.mono, file->state, area.x + cw, y + 2, KC_DiffStateColor(file->state));
            const char *name = KC_Basename(file->path);
            KC_DiffFit(name, area.x + cw * 3, y + 2, right, KC_COLOR_TEXT);
            float x = area.x + cw * 3;
            if (file->binary) x = KC_MonoText(&APP.mono, "binary ", x, y + rh, right, KC_COLOR_NUMBER);
            if (file->added > 0) x = KC_MonoText(&APP.mono, TextFormat("+%d ", file->added), x, y + rh, right, KC_COLOR_ADDED);
            if (file->deleted > 0) x = KC_MonoText(&APP.mono, TextFormat("-%d ", file->deleted), x, y + rh, right, KC_COLOR_DELETED);
            KC_DiffFit(TextFormat("%.*s", (int)(name - file->path), file->path), x, y + rh, right, i == KC_DIFF.file ? KC_COLOR_TEXT : KC_COLOR_NUMBER);
        }
        if (diff->cut) KC_DiffFit("(too long: the rest is not shown)", area.x + cw, area.y + diff->file_count * rh * 2 - KC_DIFF.files_scroll + 2, right, KC_COLOR_NUMBER);
        KC_DrawScrollbar((Rectangle){ area.x + area.width - KC_SCROLLBAR_W, area.y, KC_SCROLLBAR_W, area.height }, KC_DIFF.files_scroll, content, area.height, true);
    EndScissorMode();
}

// The file as it is now in the project
static void KC_DiffOpenFile(const KC_GitFile *file)
{
    char path[KC_PATH_MAX];
    snprintf(path, sizeof(path), "%s/%s", KC_DIFF.diff.root, file->path);
    if (access(path, F_OK) != 0) KC_AppStatus(true, "%s is not there now", file->path);
    else if (KC_IsImageName(path, strlen(path))) KC_SpaceOpenImagePath(path);
    else if (KC_AppOpenFile(path, 0)) GUI_RaiseWindow(KC_WIN_ID(EKC_Win_Editor));
}

void KC_DiffContents(GUI_Window *window)
{
    KC_WindowSurface(window);
    KC_DiffPoll();
    const KC_GitDiff *diff  = &KC_DIFF.diff;
    const KC_GitFile *file  = KC_DIFF.file < diff->file_count ? &diff->files[KC_DIFF.file] : NULL;
    bool ship               = strcmp(KC_DIFF.hash, KC_GIT_SHIP) == 0;
    bool commit             = ship ? diff->author[0] != '\0' : KC_DIFF.hash[0] != '\0';
    const char *totals      = TextFormat("%d file%s  +%d  -%d", diff->file_count, diff->file_count == 1 ? "" : "s", diff->added, diff->deleted);
    GUI_GridForXY(0, KC_ROW_H, 0);
    if (ship && commit) GUI_Text(GUI_MakeBox(GUI_GridNextY()), "Nothing left to integrate. The ship's last commit:");
    GUI_Text(GUI_MakeBox(GUI_GridNextY()), commit ? diff->subject : !ship ? "Uncommitted changes"
        : diff->subject[0] != '\0' ? TextFormat("The ship's work, not in %s yet (committed or not)", diff->subject) : "The ship's work, not committed yet");
    if (commit) {
        char age[32];
        KC_GitAge(diff->time, (int64_t)time(NULL), age, sizeof(age));
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("%.7s%s%s  %s  %s", ship ? "" : KC_DIFF.hash, ship ? "" : "  ", diff->author, age, totals));
        // What its message explains, the first lines
        int shown = 0;
        for (const char *line = diff->body; *line != '\0' && shown < 3;) {
            int length = (int)strcspn(line, "\n");
            if (length > 0 && strncasecmp(line, "Co-Authored-By:", 15) != 0) {
                GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("%.*s", length < 400 ? length : 400, line));
                shown++;
            }
            line += length + (line[length] == '\n');
        }
    } else {
        GUI_Text(GUI_MakeBox(GUI_GridNextY()), TextFormat("%s  %s", KC_Basename(KC_DIFF.dir), totals));
    }
    GUI_GridForXY(0, -120, 0);
    Rectangle area  = GUI_GridNextY(), files = area, lines = area;
    files.width     = Clamp(area.width * 0.28f, 140, 320 * (float)APP.mono.scale);
    lines.x         += files.width + 4;
    lines.width     -= files.width + 4;
    KC_DiffFiles(files);
    if (file != NULL) {
        Rectangle name  = { lines.x, lines.y, lines.width - 90, KC_ROW_H }, open = { lines.x + lines.width - 86, lines.y, 86, KC_ROW_H };
        GUI_Text(GUI_MakeBox(name), file->old_path != NULL ? TextFormat("%s  (was %s)", file->path, file->old_path) : file->path);
        if (file->state != 'D' && GUI_Button(GUI_MakeBox(open), "Open", NULL)) KC_DiffOpenFile(file);
        lines.y         += KC_ROW_H + 2;
        lines.height    -= KC_ROW_H + 2;
    }
    KC_DiffLines(lines);
}
// < DIFF WINDOW
#endif
// < MODULE: UI DIFF
