#pragma once
// > MODULE: TERMINAL
// A process on a Linux pseudoterminal, emulated with libvterm. The shell,
// Claude Code and the project commands all run on it.
//
//  1. KC_TermInit, then KC_TermSpawn / KC_TermSpawnShell / KC_TermSpawnCommand
//  2. KC_TermPoll every frame: reads its output (never blocks), reaps it
//  3. KC_TermKey / KC_TermChar / KC_TermPaste send what the user types
//  4. KC_TermGetCell reads the screen (rows >= 0) and the scrollback (rows < 0)
//  5. KC_TermClose ends the process and frees everything
//
// KC_TermSave and KC_TermRestore pass a terminal to another executable in this
// same process (execve): its children and its open PTY are still its own, and
// the screen goes as the escape sequences that draw it, which any version reads.
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "vterm.h"

#define KC_TERM_SCROLLBACK  5000
#define KC_TERM_TITLE_MAX   64
#define KC_TERM_PATH_MAX    4096

// Cell attributes (KC_TermCell.attr)
#define KC_TERM_BOLD        0x01
#define KC_TERM_UNDERLINE   0x02
#define KC_TERM_ITALIC      0x04
#define KC_TERM_REVERSE     0x08
#define KC_TERM_WIDE        0x10    // First half of a double-width character
#define KC_TERM_DEFAULT_FG  0x20
#define KC_TERM_DEFAULT_BG  0x40
#define KC_TERM_CONTINUED   0xFFFFFFFFu     // .ch of the second half of a wide character

// > TYPES
typedef struct {
    uint32_t        ch;             // Codepoint, 0 for an empty cell
    uint8_t         fg[3];
    uint8_t         bg[3];
    uint8_t         attr;
} KC_TermCell;

typedef struct {
    int             cols;
    KC_TermCell     cells[];
} KC_TermLine;

typedef struct {
    VTerm           *vt;
    VTermScreen     *screen;
    int             rows, cols;
    // Process
    int             fd;             // PTY master, -1 when closed
    pid_t           pid;            // Also the process group, -1 when none
    bool            running;
    int             exit_status;    // Exit code, 128 + signal, -1 while running
    double          stop_time;      // When KC_TermStop sent SIGTERM (seconds), 0 if not
    char            *out;           // Bytes for the process that the PTY did not take yet
    size_t          out_length, out_capacity;
    // Screen state from libvterm
    bool            cursor_visible;
    bool            alt_screen;
    int             mouse_mode;     // VTERM_PROP_MOUSE_*: the program wants the mouse
    // Scrollback ring, oldest first
    KC_TermLine     *scrollback[KC_TERM_SCROLLBACK];
    int             sb_start;
    int             sb_count;
    // Counts the bytes read: the view follows new output when it changes
    uint64_t        output_bytes;
    char            recent[256];    // The last ones: a sequence may be cut there (KC_TermSave)
    size_t          recent_length;
    char            title[KC_TERM_TITLE_MAX];
    char            cwd[KC_TERM_PATH_MAX];
} KC_Terminal;

// > INDEX
bool    KC_TermInit(KC_Terminal *term, int rows, int cols);
bool    KC_TermSpawn(KC_Terminal *term, const char *title, const char *cwd, char *const argv[]);
bool    KC_TermSpawnShell(KC_Terminal *term, const char *cwd);
bool    KC_TermSpawnCommand(KC_Terminal *term, const char *title, const char *cwd, const char *command);
void    KC_TermPoll(KC_Terminal *term, double now);
void    KC_TermResize(KC_Terminal *term, int rows, int cols);
void    KC_TermStop(KC_Terminal *term, double now);
void    KC_TermClose(KC_Terminal *term);
// Input
void    KC_TermKey(KC_Terminal *term, VTermKey key, VTermModifier mod);
void    KC_TermChar(KC_Terminal *term, uint32_t codepoint, VTermModifier mod);
void    KC_TermPaste(KC_Terminal *term, const char *text);
void    KC_TermMouse(KC_Terminal *term, int row, int col, int button, bool pressed, VTermModifier mod);
// Output
bool    KC_TermGetCell(const KC_Terminal *term, int row, int col, KC_TermCell *cell);
void    KC_TermCursor(const KC_Terminal *term, int *row, int *col);
size_t  KC_TermText(const KC_Terminal *term, int row0, int col0, int row1, int col1, char *out, size_t cap);
// All of it but what the process does not see; afterwards `term` is only good to
// be closed or forgotten (its full-screen program's screen was left)
bool    KC_TermSave(KC_Terminal *term, FILE *file);
// False when the file or the process are not what it says: nothing is left open
bool    KC_TermRestore(KC_Terminal *term, FILE *file);
void    KC_TermInherit(const KC_Terminal *term);    // Its PTY stays open in the next executable
// Writes text into the screen as if the process had printed it (status lines)
void    KC_TermEcho(KC_Terminal *term, const char *text);

// > IMPLEMENTATION
#ifdef IMPLEMENT_ALL

// Bytes read from the process in one KC_TermPoll: a flood of output does not
// freeze the frame, the rest is read next frame
#define KC_TERM_READ_BUDGET (256 * 1024)
// Seconds between SIGTERM and SIGKILL in KC_TermStop
#define KC_TERM_KILL_AFTER  2.0

// > OUTBOX
// What the terminal sends to the process (keys, paste, replies to queries)
// waits in the outbox until the PTY takes it: writing never blocks the GUI.
static void KC_TermQueue(KC_Terminal *term, const char *bytes, size_t length)
{
    if (length == 0) return;
    if (term->out_length + length > term->out_capacity) {
        size_t capacity = term->out_capacity ? term->out_capacity : 1024;
        while (capacity < term->out_length + length) capacity *= 2;
        char *grown = realloc(term->out, capacity);
        if (grown == NULL) return;
        term->out           = grown;
        term->out_capacity  = capacity;
    }
    memcpy(term->out + term->out_length, bytes, length);
    term->out_length += length;
}

static void KC_TermFlush(KC_Terminal *term)
{
    if (term->out_length == 0) return;
    if (term->fd < 0) { term->out_length = 0; return; }
    ssize_t written = write(term->fd, term->out, term->out_length);
    if (written > 0) {
        memmove(term->out, term->out + written, term->out_length - (size_t)written);
        term->out_length -= (size_t)written;
    } else if (written < 0 && errno != EAGAIN && errno != EINTR) {
        term->out_length = 0;
    }
}

static void KC_TermOutput(const char *bytes, size_t length, void *user)
{
    KC_TermQueue(user, bytes, length);
}
// < OUTBOX

// > COLORS
// The colors of the file editor (ImKairos's GUI_SyntaxColor; test_gui checks
// that they are the same), so code looks the same in a terminal
#define KC_TERM_KEYWORD     {  86, 156, 214 }
#define KC_TERM_STRING      { 222, 132,  82 }
#define KC_TERM_NUMBER      { 181, 206, 168 }
#define KC_TERM_COMMENT     { 110, 150,  90 }
#define KC_TERM_FUNCTION    { 226, 222, 200 }
#define KC_TERM_KEY         { 156, 220, 254 }
#define KC_TERM_TEXT        { 212, 212, 212 }

// The 16 ANSI colors, by what highlighters use them for (Claude Code's code
// blocks: red strings, green comments, yellow functions, cyan keys, bright
// blue keywords). Bright red and bright yellow stay errors and warnings
static const uint8_t KC_TERM_PALETTE[16][3] = {
    {  18,  18,  20 }, KC_TERM_STRING, KC_TERM_COMMENT, KC_TERM_FUNCTION,
    KC_TERM_KEYWORD, { 197, 134, 192 }, KC_TERM_KEY, KC_TERM_TEXT,
    { 110, 112, 118 }, { 241,  76,  76 }, KC_TERM_NUMBER, { 229, 200, 120 },
    KC_TERM_KEYWORD, { 214, 154, 210 }, KC_TERM_KEY, { 240, 240, 240 },
};

// Monokai Extended, the true colors of Claude Code's diffs (and of bat), as
// the editor's. Only these exact text colors: any other is the program's own
static void KC_TermSyntaxColor(uint8_t rgb[3])
{
    static const struct { uint8_t from[3], to[3]; } colors[] = {
        { { 249,  38, 114 }, KC_TERM_KEYWORD },     // Keywords, operators
        { { 102, 217, 239 }, KC_TERM_KEYWORD },     // Types, storage
        { { 166, 226,  46 }, KC_TERM_FUNCTION },
        { { 230, 219, 116 }, KC_TERM_STRING },
        { { 190, 132, 255 }, KC_TERM_NUMBER },      // Numbers, constants
        { { 117, 113,  94 }, KC_TERM_COMMENT },
        { { 253, 151,  31 }, KC_TERM_TEXT },        // Parameters
        { { 248, 248, 242 }, KC_TERM_TEXT },
    };
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
        if (memcmp(rgb, colors[i].from, 3) != 0) continue;
        memcpy(rgb, colors[i].to, 3);
        return;
    }
}
// < COLORS

// > CELLS
static KC_TermCell KC_TermConvertCell(const VTermScreen *screen, const VTermScreenCell *source)
{
    KC_TermCell cell = { 0 };
    VTermColor fg = source->fg, bg = source->bg;
    cell.ch = source->chars[0];
    if (source->attrs.bold)         cell.attr |= KC_TERM_BOLD;
    if (source->attrs.underline)    cell.attr |= KC_TERM_UNDERLINE;
    if (source->attrs.italic)       cell.attr |= KC_TERM_ITALIC;
    if (source->attrs.reverse)      cell.attr |= KC_TERM_REVERSE;
    if (source->width == 2)         cell.attr |= KC_TERM_WIDE;
    if (VTERM_COLOR_IS_DEFAULT_FG(&fg)) cell.attr |= KC_TERM_DEFAULT_FG;
    if (VTERM_COLOR_IS_DEFAULT_BG(&bg)) cell.attr |= KC_TERM_DEFAULT_BG;
    vterm_screen_convert_color_to_rgb(screen, &fg);
    vterm_screen_convert_color_to_rgb(screen, &bg);
    cell.fg[0] = fg.rgb.red; cell.fg[1] = fg.rgb.green; cell.fg[2] = fg.rgb.blue;
    KC_TermSyntaxColor(cell.fg);
    cell.bg[0] = bg.rgb.red; cell.bg[1] = bg.rgb.green; cell.bg[2] = bg.rgb.blue;
    return cell;
}

static const KC_TermLine *KC_TermScrollbackLine(const KC_Terminal *term, int index)
{
    if (index < 0 || index >= term->sb_count) return NULL;
    return term->scrollback[(term->sb_start + index) % KC_TERM_SCROLLBACK];
}
// < CELLS

// > LIBVTERM CALLBACKS
static int KC_TermPushLine(int cols, const VTermScreenCell *cells, void *user)
{
    KC_Terminal *term = user;
    int used = cols;
    // Trailing empty cells are not kept
    while (used > 0 && cells[used - 1].chars[0] == 0 && VTERM_COLOR_IS_DEFAULT_BG(&cells[used - 1].bg))
        used--;
    KC_TermLine *line = malloc(sizeof(KC_TermLine) + (size_t)used * sizeof(KC_TermCell));
    if (line == NULL) return 0;
    line->cols = used;
    for (int i = 0; i < used; i++)
        line->cells[i] = KC_TermConvertCell(term->screen, &cells[i]);

    if (term->sb_count == KC_TERM_SCROLLBACK) {
        free(term->scrollback[term->sb_start]);
        term->scrollback[term->sb_start] = line;
        term->sb_start = (term->sb_start + 1) % KC_TERM_SCROLLBACK;
    } else {
        term->scrollback[(term->sb_start + term->sb_count) % KC_TERM_SCROLLBACK] = line;
        term->sb_count++;
    }
    return 1;
}

static int KC_TermPopLine(int cols, VTermScreenCell *cells, void *user)
{
    KC_Terminal *term = user;
    if (term->sb_count == 0) return 0;
    int index           = (term->sb_start + term->sb_count - 1) % KC_TERM_SCROLLBACK;
    KC_TermLine *line   = term->scrollback[index];
    VTermColor default_fg, default_bg;
    vterm_state_get_default_colors(vterm_obtain_state(term->vt), &default_fg, &default_bg);
    for (int i = 0; i < cols; i++) {
        VTermScreenCell *cell = &cells[i];
        memset(cell, 0, sizeof(*cell));
        cell->width = 1;
        cell->fg    = default_fg;
        cell->bg    = default_bg;
        if (i >= line->cols) continue;
        KC_TermCell source = line->cells[i];
        cell->chars[0]          = source.ch == KC_TERM_CONTINUED ? (uint32_t)-1 : source.ch;
        cell->width             = (source.attr & KC_TERM_WIDE) ? 2 : 1;
        cell->attrs.bold        = (source.attr & KC_TERM_BOLD) != 0;
        cell->attrs.underline   = (source.attr & KC_TERM_UNDERLINE) != 0;
        cell->attrs.italic      = (source.attr & KC_TERM_ITALIC) != 0;
        cell->attrs.reverse     = (source.attr & KC_TERM_REVERSE) != 0;
        if (!(source.attr & KC_TERM_DEFAULT_FG)) vterm_color_rgb(&cell->fg, source.fg[0], source.fg[1], source.fg[2]);
        if (!(source.attr & KC_TERM_DEFAULT_BG)) vterm_color_rgb(&cell->bg, source.bg[0], source.bg[1], source.bg[2]);
    }
    free(line);
    term->scrollback[index] = NULL;
    term->sb_count--;
    return 1;
}

static int KC_TermClearScrollback(void *user)
{
    KC_Terminal *term = user;
    for (int i = 0; i < term->sb_count; i++) {
        int index = (term->sb_start + i) % KC_TERM_SCROLLBACK;
        free(term->scrollback[index]);
        term->scrollback[index] = NULL;
    }
    term->sb_start = 0;
    term->sb_count = 0;
    return 1;
}

static int KC_TermSetProp(VTermProp prop, VTermValue *value, void *user)
{
    KC_Terminal *term = user;
    switch (prop) {
    case VTERM_PROP_CURSORVISIBLE:  term->cursor_visible = value->boolean; break;
    case VTERM_PROP_ALTSCREEN:      term->alt_screen = value->boolean; break;
    case VTERM_PROP_MOUSE:          term->mouse_mode = value->number; break;
    default: break;
    }
    return 1;
}

static const VTermScreenCallbacks KC_TERM_CALLBACKS = {
    .settermprop    = KC_TermSetProp,
    .sb_pushline    = KC_TermPushLine,
    .sb_popline     = KC_TermPopLine,
    .sb_clear       = KC_TermClearScrollback,
};
// < LIBVTERM CALLBACKS

// > LIFECYCLE
bool KC_TermInit(KC_Terminal *term, int rows, int cols)
{
    memset(term, 0, sizeof(*term));
    term->fd            = -1;
    term->pid           = -1;
    term->exit_status   = -1;
    term->rows          = rows < 2 ? 2 : rows;
    term->cols          = cols < 10 ? 10 : cols;
    term->cursor_visible = true;
    term->vt = vterm_new(term->rows, term->cols);
    if (term->vt == NULL) return false;
    vterm_set_utf8(term->vt, 1);
    vterm_output_set_callback(term->vt, KC_TermOutput, term);
    term->screen = vterm_obtain_screen(term->vt);
    vterm_screen_set_callbacks(term->screen, &KC_TERM_CALLBACKS, term);
    vterm_screen_enable_altscreen(term->screen, 1);
    vterm_screen_enable_reflow(term->screen, true);
    vterm_screen_reset(term->screen, 1);
    VTermState *state = vterm_obtain_state(term->vt);
    for (int i = 0; i < 16; i++) {
        VTermColor color;
        vterm_color_rgb(&color, KC_TERM_PALETTE[i][0], KC_TERM_PALETTE[i][1], KC_TERM_PALETTE[i][2]);
        vterm_state_set_palette_color(state, i, &color);
    }
    return true;
}

bool KC_TermSpawn(KC_Terminal *term, const char *title, const char *cwd, char *const argv[])
{
    if (term->vt == NULL || term->running || term->fd >= 0 || argv == NULL || argv[0] == NULL)
        return false;
    struct winsize size = { .ws_row = (unsigned short)term->rows, .ws_col = (unsigned short)term->cols };
    int fd      = -1;
    pid_t pid   = forkpty(&fd, NULL, NULL, &size);
    if (pid < 0) return false;
    if (pid == 0) {
        // The child: the environment is inherited (login, PATH, Claude's
        // configuration), only the terminal type is set
        if (chdir(cwd) != 0) {
            dprintf(STDERR_FILENO, "Cannot enter %s: %s\r\n", cwd, strerror(errno));
            _exit(126);
        }
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        setenv("TERM_PROGRAM", "KairosCommander", 1);
        signal(SIGPIPE, SIG_DFL);
        execvp(argv[0], argv);
        dprintf(STDERR_FILENO, "Cannot start %s: %s\r\n", argv[0], strerror(errno));
        _exit(errno == ENOENT ? 127 : 126);
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    term->fd            = fd;
    term->pid           = pid;
    term->running       = true;
    term->exit_status   = -1;
    term->stop_time     = 0;
    snprintf(term->title, sizeof(term->title), "%s", title);
    snprintf(term->cwd, sizeof(term->cwd), "%s", cwd);
    return true;
}

bool KC_TermSpawnShell(KC_Terminal *term, const char *cwd)
{
    const char *shell = getenv("SHELL");
    if (shell == NULL || shell[0] == '\0') shell = "/bin/sh";
    const char *name = strrchr(shell, '/');
    char *argv[] = { (char *)shell, NULL };
    return KC_TermSpawn(term, name ? name + 1 : shell, cwd, argv);
}

bool KC_TermSpawnCommand(KC_Terminal *term, const char *title, const char *cwd, const char *command)
{
    char *argv[] = { "/bin/sh", "-c", (char *)command, NULL };
    return KC_TermSpawn(term, title, cwd, argv);
}

static void KC_TermRecent(KC_Terminal *term, const char *bytes, size_t count)
{
    size_t size = sizeof(term->recent);
    if (count > size) { bytes += count - size; count = size; }
    size_t kept = term->recent_length + count > size ? size - count : term->recent_length;
    memmove(term->recent, term->recent + term->recent_length - kept, kept);
    memcpy(term->recent + kept, bytes, count);
    term->recent_length = kept + count;
}

static void KC_TermRead(KC_Terminal *term)
{
    char buffer[16384];
    size_t total = 0;
    while (term->fd >= 0 && total < KC_TERM_READ_BUDGET) {
        ssize_t count = read(term->fd, buffer, sizeof(buffer));
        if (count > 0) {
            vterm_input_write(term->vt, buffer, (size_t)count);
            term->output_bytes += (uint64_t)count;
            KC_TermRecent(term, buffer, (size_t)count);
            total += (size_t)count;
            continue;
        }
        if (count < 0 && (errno == EAGAIN || errno == EINTR)) break;
        // EOF or EIO: nothing holds the other side any more
        close(term->fd);
        term->fd = -1;
    }
}

void KC_TermPoll(KC_Terminal *term, double now)
{
    if (term->vt == NULL) return;
    KC_TermFlush(term);
    KC_TermRead(term);
    KC_TermFlush(term);     // Replies to what the process asked (cursor position...)
    if (!term->running) return;

    int status;
    if (waitpid(term->pid, &status, WNOHANG) == term->pid) {
        KC_TermRead(term);
        term->running       = false;
        term->exit_status   = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
        char line[64];
        snprintf(line, sizeof(line), "\r\n\033[7m[exit %d]\033[0m\r\n", term->exit_status);
        KC_TermEcho(term, line);
        return;
    }
    if (term->stop_time > 0 && now - term->stop_time > KC_TERM_KILL_AFTER)
        kill(-term->pid, SIGKILL);
}

void KC_TermResize(KC_Terminal *term, int rows, int cols)
{
    if (rows < 2) rows = 2;
    if (cols < 10) cols = 10;
    if (term->vt == NULL || (rows == term->rows && cols == term->cols)) return;
    term->rows = rows;
    term->cols = cols;
    vterm_set_size(term->vt, rows, cols);
    if (term->fd >= 0) {
        struct winsize size = { .ws_row = (unsigned short)rows, .ws_col = (unsigned short)cols };
        ioctl(term->fd, TIOCSWINSZ, &size);
    }
}

// The process group gets SIGTERM, then SIGKILL if it is still running
// KC_TERM_KILL_AFTER seconds later (KC_TermPoll)
void KC_TermStop(KC_Terminal *term, double now)
{
    if (!term->running) return;
    if (kill(-term->pid, SIGTERM) != 0) kill(term->pid, SIGTERM);
    if (term->stop_time == 0) term->stop_time = now;
}

void KC_TermClose(KC_Terminal *term)
{
    if (term->running) {
        kill(-term->pid, SIGHUP);
        kill(-term->pid, SIGTERM);
        int status;
        for (int i = 0; i < 30 && waitpid(term->pid, &status, WNOHANG) == 0; i++) {
            struct timespec wait = { 0, 10 * 1000 * 1000 };
            nanosleep(&wait, NULL);
            if (i == 29) {
                kill(-term->pid, SIGKILL);
                waitpid(term->pid, &status, 0);
            }
        }
        term->running = false;
    }
    if (term->fd >= 0) close(term->fd);
    term->fd = -1;
    if (term->vt != NULL) {
        KC_TermClearScrollback(term);
        vterm_free(term->vt);
    }
    term->vt        = NULL;
    term->screen    = NULL;
    free(term->out);
    term->out           = NULL;
    term->out_length    = 0;
    term->out_capacity  = 0;
}
// < LIFECYCLE

// > INPUT
void KC_TermKey(KC_Terminal *term, VTermKey key, VTermModifier mod)
{
    if (term->vt == NULL) return;
    vterm_keyboard_key(term->vt, key, mod);
    KC_TermFlush(term);
}

void KC_TermChar(KC_Terminal *term, uint32_t codepoint, VTermModifier mod)
{
    if (term->vt == NULL) return;
    vterm_keyboard_unichar(term->vt, codepoint, mod);
    KC_TermFlush(term);
}

// Bracketed when the program asked for it; new lines are sent as Enter
void KC_TermPaste(KC_Terminal *term, const char *text)
{
    if (term->vt == NULL || text == NULL) return;
    vterm_keyboard_start_paste(term->vt);
    for (const char *c = text; *c != '\0'; c++) {
        if (*c == '\r' && c[1] == '\n') continue;
        KC_TermQueue(term, *c == '\n' ? "\r" : c, 1);
    }
    vterm_keyboard_end_paste(term->vt);
    KC_TermFlush(term);
}

void KC_TermMouse(KC_Terminal *term, int row, int col, int button, bool pressed, VTermModifier mod)
{
    if (term->vt == NULL) return;
    vterm_mouse_move(term->vt, row, col, mod);
    if (button > 0) vterm_mouse_button(term->vt, button, pressed, mod);
    KC_TermFlush(term);
}
// < INPUT

// > OUTPUT
bool KC_TermGetCell(const KC_Terminal *term, int row, int col, KC_TermCell *cell)
{
    memset(cell, 0, sizeof(*cell));
    cell->attr = KC_TERM_DEFAULT_FG | KC_TERM_DEFAULT_BG;
    if (term->vt == NULL || col < 0 || col >= term->cols) return false;
    if (row >= 0) {
        if (row >= term->rows) return false;
        VTermScreenCell source;
        if (!vterm_screen_get_cell(term->screen, (VTermPos){ .row = row, .col = col }, &source))
            return false;
        *cell = KC_TermConvertCell(term->screen, &source);
        return true;
    }
    const KC_TermLine *line = KC_TermScrollbackLine(term, term->sb_count + row);
    if (line == NULL) return false;
    if (col < line->cols) *cell = line->cells[col];
    return true;
}

void KC_TermCursor(const KC_Terminal *term, int *row, int *col)
{
    VTermPos position = { 0 };
    if (term->vt != NULL) vterm_state_get_cursorpos(vterm_obtain_state(term->vt), &position);
    *row = position.row;
    *col = position.col;
}

static size_t KC_TermPutUTF8(uint32_t c, char *out)
{
    if (c < 0x80)       { out[0] = (char)c; return 1; }
    if (c < 0x800)      { out[0] = (char)(0xC0 | (c >> 6)); out[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000)    { out[0] = (char)(0xE0 | (c >> 12)); out[1] = (char)(0x80 | ((c >> 6) & 0x3F));
                          out[2] = (char)(0x80 | (c & 0x3F)); return 3; }
    out[0] = (char)(0xF0 | (c >> 18)); out[1] = (char)(0x80 | ((c >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((c >> 6) & 0x3F)); out[3] = (char)(0x80 | (c & 0x3F));
    return 4;
}

// Text from (row0, col0) to (row1, col1), both included, rows as in
// KC_TermGetCell. Trailing spaces of each row are dropped.
size_t KC_TermText(const KC_Terminal *term, int row0, int col0, int row1, int col1, char *out, size_t cap)
{
    size_t used = 0;
    if (cap == 0) return 0;
    for (int row = row0; row <= row1; row++) {
        int first   = row == row0 ? col0 : 0;
        int last    = row == row1 ? col1 : term->cols - 1;
        size_t line_start = used, line_end = used;
        for (int col = first; col <= last; col++) {
            KC_TermCell cell;
            char bytes[4];
            KC_TermGetCell(term, row, col, &cell);
            if (cell.ch == KC_TERM_CONTINUED) continue;
            size_t length = KC_TermPutUTF8(cell.ch ? cell.ch : ' ', bytes);
            if (used + length + 2 > cap) { out[used] = '\0'; return used; }
            memcpy(out + used, bytes, length);
            used += length;
            if (cell.ch != 0 && cell.ch != ' ') line_end = used;
        }
        used = line_end > line_start ? line_end : line_start;
        if (row < row1) out[used++] = '\n';
    }
    out[used] = '\0';
    return used;
}

void KC_TermEcho(KC_Terminal *term, const char *text)
{
    if (term->vt != NULL) vterm_input_write(term->vt, text, strlen(text));
}
// < OUTPUT

// > SAVE
#define KC_TERM_SAVE_MAX    (64 * 1024 * 1024)

// Where an escape sequence or a character cut by the last read begins in
// `bytes`; `length` when none is
static size_t KC_TermCut(const char *bytes, size_t length)
{
    size_t start = length;
    for (size_t i = 0; i < length; i++) {
        if (bytes[i] != '\033') continue;
        // From this one on, until its end
        size_t at = i + 1;
        while (at < length && bytes[at] >= 0x20 && bytes[at] <= 0x2F) at++;
        if (at >= length) { start = i; break; }
        if (bytes[at] == '[') {
            for (at++; at < length && (unsigned char)bytes[at] >= 0x20 && bytes[at] < 0x40; ) at++;
        } else if (strchr("]P_^X", bytes[at]) != NULL) {
            while (at < length && bytes[at] != '\a' && !(bytes[at] == '\033' && at + 1 < length && bytes[at + 1] == '\\')) at++;
            if (at < length && bytes[at] == '\033') at++;
        }
        if (at >= length) { start = i; break; }
        i = at;
    }
    if (start < length) return start;
    // A UTF-8 character without all of its bytes
    for (size_t back = 1; back <= 3 && back <= length; back++) {
        unsigned char c = (unsigned char)bytes[length - back];
        if ((c & 0xC0) == 0x80) continue;
        size_t whole = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        return whole > back ? length - back : length;
    }
    return length;
}

static void KC_TermSavePen(FILE *out, const KC_TermCell *cell)
{
    fprintf(out, "\033[0%s%s%s%s", cell->attr & KC_TERM_BOLD ? ";1" : "", cell->attr & KC_TERM_ITALIC ? ";3" : "",
        cell->attr & KC_TERM_UNDERLINE ? ";4" : "", cell->attr & KC_TERM_REVERSE ? ";7" : "");
    if (!(cell->attr & KC_TERM_DEFAULT_FG)) fprintf(out, ";38;2;%d;%d;%d", cell->fg[0], cell->fg[1], cell->fg[2]);
    if (!(cell->attr & KC_TERM_DEFAULT_BG)) fprintf(out, ";48;2;%d;%d;%d", cell->bg[0], cell->bg[1], cell->bg[2]);
    fputc('m', out);
}

// One row, its empty end left out, the pen as it was before and after
static void KC_TermSaveCells(FILE *out, const KC_TermCell *cells, int count)
{
    KC_TermCell pen = { .attr = KC_TERM_DEFAULT_FG | KC_TERM_DEFAULT_BG };
    while (count > 0 && cells[count - 1].ch == 0 && (cells[count - 1].attr & KC_TERM_DEFAULT_BG)) count--;
    for (int i = 0; i < count; i++) {
        KC_TermCell cell = cells[i];
        char bytes[4];
        if (cell.ch == KC_TERM_CONTINUED) continue;
        cell.attr &= (uint8_t)~KC_TERM_WIDE;
        if (cell.attr != pen.attr || memcmp(cell.fg, pen.fg, 3) != 0 || memcmp(cell.bg, pen.bg, 3) != 0) KC_TermSavePen(out, &cell);
        pen = cell;
        fwrite(bytes, 1, KC_TermPutUTF8(cell.ch ? cell.ch : ' ', bytes), out);
    }
    fputs("\033[0m", out);
}

static void KC_TermSaveRow(FILE *out, const KC_Terminal *term, int row)
{
    KC_TermCell *cells = calloc((size_t)term->cols, sizeof(KC_TermCell));
    if (cells == NULL) return;
    for (int col = 0; col < term->cols; col++) KC_TermGetCell(term, row, col, &cells[col]);
    KC_TermSaveCells(out, cells, term->cols);
    free(cells);
}

// libvterm does not say these modes: they show in what it would send for a key
static bool KC_TermSends(KC_Terminal *term, VTermKey key, const char *expected)
{
    size_t before = term->out_length;
    if (key == VTERM_KEY_NONE) vterm_keyboard_start_paste(term->vt);
    else vterm_keyboard_key(term->vt, key, VTERM_MOD_NONE);
    size_t length = strlen(expected);
    bool sends = term->out_length - before == length && (length == 0 || memcmp(term->out + before, expected, length) == 0);
    term->out_length = before;
    return sends;
}

static bool KC_TermMouseSGR(KC_Terminal *term)
{
    size_t before = term->out_length;
    vterm_mouse_button(term->vt, 1, true, VTERM_MOD_NONE);
    bool sgr = term->out_length - before > 3 && memcmp(term->out + before, "\033[<", 3) == 0;
    vterm_mouse_button(term->vt, 1, false, VTERM_MOD_NONE);
    term->out_length = before;
    return sgr;
}

// The colors of what is written next
static KC_TermCell KC_TermPen(const KC_Terminal *term)
{
    VTermState *state = vterm_obtain_state(term->vt);
    VTermScreenCell pen = { .width = 1 };
    VTermValue value;
    if (vterm_state_get_penattr(state, VTERM_ATTR_BOLD, &value))        pen.attrs.bold      = value.boolean != 0;
    if (vterm_state_get_penattr(state, VTERM_ATTR_ITALIC, &value))      pen.attrs.italic    = value.boolean != 0;
    if (vterm_state_get_penattr(state, VTERM_ATTR_UNDERLINE, &value))   pen.attrs.underline = value.number != 0;
    if (vterm_state_get_penattr(state, VTERM_ATTR_REVERSE, &value))     pen.attrs.reverse   = value.boolean != 0;
    if (vterm_state_get_penattr(state, VTERM_ATTR_FOREGROUND, &value))  pen.fg = value.color;
    if (vterm_state_get_penattr(state, VTERM_ATTR_BACKGROUND, &value))  pen.bg = value.color;
    return KC_TermConvertCell(term->screen, &pen);
}

static void KC_TermSaveScreen(KC_Terminal *term, FILE *out)
{
    static const int mouse[] = { 0, 1000, 1002, 1003 };
    bool alt            = term->alt_screen, cursor_visible = term->cursor_visible;
    int mouse_mode      = term->mouse_mode, row, col;
    bool sgr            = mouse_mode > 0 && KC_TermMouseSGR(term);
    bool paste          = KC_TermSends(term, VTERM_KEY_NONE, "\033[200~");
    bool cursor_keys    = KC_TermSends(term, VTERM_KEY_UP, "\033OA");
    bool keypad         = KC_TermSends(term, VTERM_KEY_KP_0, "\033Op");
    KC_TermCell pen     = KC_TermPen(term), pen_under;

    // A full-screen program's screen, then the one under it
    char *full = NULL;
    size_t full_size = 0;
    if (alt) {
        FILE *screen = open_memstream(&full, &full_size);
        if (screen != NULL) {
            for (row = 0; row < term->rows; row++) {
                fprintf(screen, "\033[%d;1H", row + 1);
                KC_TermSaveRow(screen, term, row);
            }
            KC_TermCursor(term, &row, &col);
            fprintf(screen, "\033[%d;%dH", row + 1, col + 1);
            fclose(screen);
        }
        KC_TermEcho(term, "\033[?1049l");
    }
    for (int i = 0; i < term->sb_count; i++) {
        const KC_TermLine *line = KC_TermScrollbackLine(term, i);
        KC_TermSaveCells(out, line->cells, line->cols);
        fputs("\r\n", out);
    }
    for (int i = 0; i < term->rows; i++) {
        if (i > 0) fputs("\r\n", out);
        KC_TermSaveRow(out, term, i);
    }
    KC_TermCursor(term, &row, &col);
    fprintf(out, "\033[%d;%dH", row + 1, col + 1);
    if (alt) {
        pen_under = KC_TermPen(term);       // Comes back with the cursor
        KC_TermSavePen(out, &pen_under);
        fputs("\033[?1049h", out);
        if (full != NULL) fwrite(full, 1, full_size, out);
    }
    free(full);
    if (mouse_mode > 0 && mouse_mode <= 3) fprintf(out, "\033[?%dh", mouse[mouse_mode]);
    if (sgr)                fputs("\033[?1006h", out);
    if (paste)              fputs("\033[?2004h", out);
    if (cursor_keys)        fputs("\033[?1h", out);
    if (keypad)             fputs("\033=", out);
    if (!cursor_visible)    fputs("\033[?25l", out);
    KC_TermSavePen(out, &pen);
    size_t cut = KC_TermCut(term->recent, term->recent_length);
    fwrite(term->recent + cut, 1, term->recent_length - cut, out);
}

bool KC_TermSave(KC_Terminal *term, FILE *file)
{
    char *screen = NULL;
    size_t size = 0;
    if (term->vt == NULL) return false;
    FILE *out = open_memstream(&screen, &size);
    if (out == NULL) return false;
    KC_TermSaveScreen(term, out);
    bool ok = !ferror(out);
    ok = fclose(out) == 0 && ok;
    fprintf(file, "size %d %d\nfd %d\npid %d\nexit %d\nstopping %d\nbytes %llu\n", term->rows, term->cols, term->fd,
        term->running ? (int)term->pid : -1, term->exit_status, term->stop_time > 0, (unsigned long long)term->output_bytes);
    fprintf(file, "title %.*s\ncwd %.*s\n", (int)strcspn(term->title, "\n"), term->title, (int)strcspn(term->cwd, "\n"), term->cwd);
    fprintf(file, "screen %zu\n", size);
    if (ok) fwrite(screen, 1, size, file);
    fprintf(file, "\ninput %zu\n", term->out_length);
    fwrite(term->out != NULL ? term->out : "", 1, term->out_length, file);
    fputs("\nterminal end\n", file);
    free(screen);
    return ok && !ferror(file);
}

void KC_TermInherit(const KC_Terminal *term)
{
    if (term->fd >= 0) fcntl(term->fd, F_SETFD, 0);
}

static bool KC_TermIsMaster(int fd)
{
    unsigned number;
    return fd > 2 && ioctl(fd, TIOCGPTN, &number) == 0;
}

static char *KC_TermReadBlock(FILE *file, size_t size)
{
    char *block = size <= KC_TERM_SAVE_MAX ? malloc(size + 1) : NULL;
    if (block == NULL) return NULL;
    if (fread(block, 1, size, file) == size && fgetc(file) == '\n') return block;
    free(block);
    return NULL;
}

bool KC_TermRestore(KC_Terminal *term, FILE *file)
{
    // Keys not known are of a newer version, that can go without them
    static char line[KC_TERM_PATH_MAX + 64];
    char *screen = NULL, *input = NULL, title[KC_TERM_TITLE_MAX] = "", cwd[KC_TERM_PATH_MAX] = "";
    size_t screen_size = 0, input_size = 0;
    int rows = 0, cols = 0, fd = -1, pid = -1, exit_status = -1, stopping = 0;
    unsigned long long bytes = 0;
    bool ended = false, broken = false;
    memset(term, 0, sizeof(*term));
    term->fd = term->pid = -1;
    while (!ended && !broken && fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        char *value = strchr(line, ' ');
        if (value == NULL) { broken = true; break; }
        *value++ = '\0';
        if (strcmp(line, "terminal") == 0)      ended = strcmp(value, "end") == 0;
        else if (strcmp(line, "size") == 0)     broken = sscanf(value, "%d %d", &rows, &cols) != 2;
        else if (strcmp(line, "fd") == 0)       fd = atoi(value);
        else if (strcmp(line, "pid") == 0)      pid = atoi(value);
        else if (strcmp(line, "exit") == 0)     exit_status = atoi(value);
        else if (strcmp(line, "stopping") == 0) stopping = atoi(value);
        else if (strcmp(line, "bytes") == 0)    bytes = strtoull(value, NULL, 10);
        else if (strcmp(line, "title") == 0)    snprintf(title, sizeof(title), "%s", value);
        else if (strcmp(line, "cwd") == 0)      snprintf(cwd, sizeof(cwd), "%s", value);
        else if (strcmp(line, "screen") == 0 && screen == NULL)
            broken = (screen = KC_TermReadBlock(file, screen_size = strtoull(value, NULL, 10))) == NULL;
        else if (strcmp(line, "input") == 0 && input == NULL)
            broken = (input = KC_TermReadBlock(file, input_size = strtoull(value, NULL, 10))) == NULL;
    }
    // The PTY is one, and the process a child of this one
    siginfo_t info;
    bool child  = pid > 1 && waitid(P_PID, (id_t)pid, &info, WEXITED | WNOHANG | WNOWAIT) == 0;
    bool master = KC_TermIsMaster(fd);
    bool ok = ended && !broken && screen != NULL && rows >= 2 && rows < 5000 && cols >= 10 && cols < 5000
        && (fd < 0 || master) && (pid < 0 || child) && KC_TermInit(term, rows, cols);
    if (ok) {
        vterm_input_write(term->vt, screen, screen_size);
        term->out_length    = 0;
        term->output_bytes  = bytes;
        size_t cut          = KC_TermCut(screen, screen_size);
        KC_TermRecent(term, screen + cut, screen_size - cut);
        snprintf(term->title, sizeof(term->title), "%s", title);
        snprintf(term->cwd, sizeof(term->cwd), "%s", cwd);
        if (input != NULL) KC_TermQueue(term, input, input_size);
        term->exit_status   = exit_status;
        term->stop_time     = stopping ? 1e-6 : 0;
    }
    term->fd        = master ? fd : -1;
    term->pid       = child ? pid : -1;
    term->running   = child;
    if (master) {
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    }
    free(screen);
    free(input);
    if (!ok) KC_TermClose(term);
    return ok;
}
// < SAVE
#endif
// < MODULE: TERMINAL
