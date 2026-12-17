// Terminal tests: real processes on a real PTY, read through libvterm
#define IMPLEMENT_ALL 1
#include "_terminal.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); failures++; } } while (0)

static double Now(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec / 1e9;
}

// Polls until the process ends (or `seconds` pass)
static void WaitExit(KC_Terminal *term, double seconds)
{
    double end = Now() + seconds;
    while (term->running && Now() < end) {
        KC_TermPoll(term, Now());
        usleep(2000);
    }
    KC_TermPoll(term, Now());
}

// Polls until the screen or scrollback contains `text`
static bool WaitText(KC_Terminal *term, const char *text, double seconds)
{
    static char all[1 << 16];
    double end = Now() + seconds;
    do {
        KC_TermPoll(term, Now());
        KC_TermText(term, -term->sb_count, 0, term->rows - 1, term->cols - 1, all, sizeof(all));
        if (strstr(all, text) != NULL) return true;
        usleep(2000);
    } while (Now() < end);
    return false;
}

static void TestOutputAndColor(void)
{
    KC_Terminal term;
    char row[256];
    CHECK(KC_TermInit(&term, 10, 40));
    CHECK(KC_TermSpawnCommand(&term, "printf", "/", "printf 'plain \\033[31mred\\033[0m\\n'"));
    WaitExit(&term, 5);
    CHECK(!term.running);
    CHECK(term.exit_status == 0);
    KC_TermText(&term, 0, 0, 0, term.cols - 1, row, sizeof(row));
    CHECK(strcmp(row, "plain red") == 0);
    KC_TermCell plain, red;
    KC_TermGetCell(&term, 0, 0, &plain);
    KC_TermGetCell(&term, 0, 6, &red);
    CHECK(plain.ch == 'p' && (plain.attr & KC_TERM_DEFAULT_FG));
    CHECK(red.ch == 'r' && !(red.attr & KC_TERM_DEFAULT_FG) && red.fg[0] > red.fg[1]);
    KC_TermClose(&term);
}

// Claude Code's Monokai text as the editor's colors; other colors stay
static void TestSyntaxColors(void)
{
    static const uint8_t string[3] = KC_TERM_STRING, other[3] = { 1, 2, 3 }, back[3] = { 230, 219, 116 };
    KC_Terminal term;
    KC_TermCell cell;
    CHECK(KC_TermInit(&term, 4, 40));
    KC_TermEcho(&term, "\033[38;2;230;219;116ma\033[38;2;1;2;3mb\033[48;2;230;219;116mc\033[0;31md");
    KC_TermGetCell(&term, 0, 0, &cell);
    CHECK(memcmp(cell.fg, string, 3) == 0);
    KC_TermGetCell(&term, 0, 1, &cell);
    CHECK(memcmp(cell.fg, other, 3) == 0);
    KC_TermGetCell(&term, 0, 2, &cell);
    CHECK(memcmp(cell.bg, back, 3) == 0);
    KC_TermGetCell(&term, 0, 3, &cell);
    CHECK(memcmp(cell.fg, string, 3) == 0);
    KC_TermClose(&term);
}

static void TestExitStatusAndDirectory(void)
{
    KC_Terminal term;
    CHECK(KC_TermInit(&term, 10, 60));
    CHECK(KC_TermSpawnCommand(&term, "pwd", "/tmp", "pwd; exit 3"));
    WaitExit(&term, 5);
    CHECK(term.exit_status == 3);
    CHECK(WaitText(&term, "/tmp", 1));
    CHECK(WaitText(&term, "[exit 3]", 1));
    KC_TermClose(&term);
}

static void TestEnvironmentInherited(void)
{
    KC_Terminal term;
    setenv("KC_TEST_INHERITED", "kept", 1);
    CHECK(KC_TermInit(&term, 10, 60));
    CHECK(KC_TermSpawnCommand(&term, "env", "/", "echo \"$KC_TEST_INHERITED $TERM\""));
    WaitExit(&term, 5);
    CHECK(WaitText(&term, "kept xterm-256color", 1));
    KC_TermClose(&term);
}

static void TestScrollback(void)
{
    KC_Terminal term;
    KC_TermCell cell;
    CHECK(KC_TermInit(&term, 5, 20));
    CHECK(KC_TermSpawnCommand(&term, "seq", "/", "seq 1 100"));
    WaitExit(&term, 5);
    CHECK(term.sb_count >= 90);
    // The first line printed is the oldest in the scrollback
    CHECK(KC_TermGetCell(&term, -term.sb_count, 0, &cell) && cell.ch == '1');
    CHECK(WaitText(&term, "100", 1));
    KC_TermClose(&term);
}

static void TestKeyboardInput(void)
{
    KC_Terminal term;
    CHECK(KC_TermInit(&term, 10, 40));
    CHECK(KC_TermSpawnCommand(&term, "read", "/", "read line; echo \"got:$line\""));
    KC_TermChar(&term, 'h', VTERM_MOD_NONE);
    KC_TermChar(&term, 'i', VTERM_MOD_NONE);
    KC_TermKey(&term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
    WaitExit(&term, 5);
    CHECK(WaitText(&term, "got:hi", 1));
    KC_TermClose(&term);
}

static void TestPaste(void)
{
    KC_Terminal term;
    CHECK(KC_TermInit(&term, 10, 40));
    CHECK(KC_TermSpawnCommand(&term, "read", "/", "read a; read b; echo \"$b-$a\""));
    KC_TermPaste(&term, "one\ntwo\n");
    WaitExit(&term, 5);
    CHECK(WaitText(&term, "two-one", 1));
    KC_TermClose(&term);
}

static void TestResize(void)
{
    KC_Terminal term;
    CHECK(KC_TermInit(&term, 10, 40));
    KC_TermResize(&term, 12, 77);
    CHECK(term.rows == 12 && term.cols == 77);
    CHECK(KC_TermSpawnCommand(&term, "stty", "/", "stty size"));
    WaitExit(&term, 5);
    CHECK(WaitText(&term, "12 77", 1));
    KC_TermClose(&term);
}

// Stop ends the whole process group, children included
static void TestStopProcessGroup(void)
{
    KC_Terminal term;
    CHECK(KC_TermInit(&term, 10, 40));
    CHECK(KC_TermSpawnCommand(&term, "sleep", "/", "sleep 100 & sleep 100; echo never"));
    KC_TermPoll(&term, Now());
    usleep(100000);
    KC_TermStop(&term, Now());
    WaitExit(&term, 5);
    CHECK(!term.running);
    CHECK(term.exit_status == 128 + 15);
    KC_TermClose(&term);
}

static void TestFullScreenProgram(void)
{
    KC_Terminal term;
    char row[256];
    int cursor_row, cursor_col;
    CHECK(KC_TermInit(&term, 6, 30));
    // Clear, move the cursor to row 3 col 5 and overwrite a line in place
    CHECK(KC_TermSpawnCommand(&term, "tput", "/",
        "printf '\\033[2J\\033[3;5Hxxxx\\rAB\\033[4;1H'; sleep 0.2"));
    WaitExit(&term, 5);
    KC_TermText(&term, 2, 0, 2, term.cols - 1, row, sizeof(row));
    CHECK(strcmp(row, "AB  xxxx") == 0);
    KC_TermClose(&term);

    CHECK(KC_TermInit(&term, 6, 30));
    CHECK(KC_TermSpawnCommand(&term, "cursor", "/", "printf '\\033[2;7H'; sleep 0.3"));
    usleep(100000);
    KC_TermPoll(&term, Now());
    KC_TermCursor(&term, &cursor_row, &cursor_col);
    CHECK(cursor_row == 1 && cursor_col == 6);
    WaitExit(&term, 5);
    KC_TermClose(&term);
}

// What a program writes, as KC_TermRead gives it to the screen
static void Feed(KC_Terminal *term, const char *bytes, size_t length)
{
    vterm_input_write(term->vt, bytes, length);
    KC_TermRecent(term, bytes, length);
}

static bool SameScreen(const KC_Terminal *a, const KC_Terminal *b)
{
    int row_a, col_a, row_b, col_b;
    KC_TermCursor(a, &row_a, &col_a);
    KC_TermCursor(b, &row_b, &col_b);
    if (a->rows != b->rows || a->cols != b->cols || a->sb_count != b->sb_count || row_a != row_b || col_a != col_b
        || a->cursor_visible != b->cursor_visible || a->alt_screen != b->alt_screen || a->mouse_mode != b->mouse_mode) return false;
    for (int row = -a->sb_count; row < a->rows; row++) {
        for (int col = 0; col < a->cols; col++) {
            KC_TermCell x, y;
            KC_TermGetCell(a, row, col, &x);
            KC_TermGetCell(b, row, col, &y);
            if (x.ch == 0) x.ch = ' ';      // Never written, or a space: they look the same
            if (y.ch == 0) y.ch = ' ';
            if (memcmp(&x, &y, sizeof(x)) != 0) return false;
        }
    }
    return true;
}

// Saved and restored at any byte, what comes next goes on as if nothing had
// happened: colors, wide characters, the scrollback, a full-screen program and
// the modes it asked for
static void TestSaveAnywhere(void)
{
    static const char stream[] = "one\r\ntwo \033[1;31mred\033[0m \033[38;2;1;2;3;48;2;9;8;7mtrue\033[0m\r\n3\r\n4\r\n5\r\n6\r\nñ € 漢字 \033[7mrev\033[m\r\n"
        "\033]0;a title\033\\\033[?2004h\033[?1h\033=\033(B$ \033[4mvi"
        "\033[?1049h\033[2J\033[?1002h\033[?1006h\033[?25l\033[3;4Hfull \033[32mscreen\033[1;20Hcorner\033[5;1H~"
        "\033[?1002l\033[?25h\033[?1049l under\033[0m\r\nend é";
    size_t length = sizeof(stream) - 1;
    KC_Terminal whole, term, taken;
    for (size_t cut = 0; cut <= length; cut++) {
        CHECK(KC_TermInit(&whole, 5, 24) && KC_TermInit(&term, 5, 24));
        Feed(&whole, stream, cut);
        Feed(&term, stream, cut);
        FILE *file = tmpfile();
        CHECK(KC_TermSave(&term, file));
        KC_TermClose(&term);
        rewind(file);
        bool restored = KC_TermRestore(&taken, file);
        fclose(file);
        CHECK(restored);
        if (!restored) { KC_TermClose(&whole); continue; }
        bool same = SameScreen(&whole, &taken);
        // The same keys for the program
        bool keys = KC_TermSends(&whole, VTERM_KEY_NONE, "\033[200~") == KC_TermSends(&taken, VTERM_KEY_NONE, "\033[200~")
            && KC_TermSends(&whole, VTERM_KEY_UP, "\033OA") == KC_TermSends(&taken, VTERM_KEY_UP, "\033OA")
            && KC_TermSends(&whole, VTERM_KEY_KP_0, "\033Op") == KC_TermSends(&taken, VTERM_KEY_KP_0, "\033Op")
            && (whole.mouse_mode == 0 || KC_TermMouseSGR(&whole) == KC_TermMouseSGR(&taken));
        Feed(&whole, stream + cut, length - cut);
        Feed(&taken, stream + cut, length - cut);
        bool after = SameScreen(&whole, &taken);
        if (!same || !keys || !after) fprintf(stderr, "cut at %zu: screen %d, keys %d, after %d\n", cut, same, keys, after);
        CHECK(same && keys && after);
        KC_TermClose(&whole);
        KC_TermClose(&taken);
    }
}

// A file that is not whole, or of other processes: refused, and nothing of it
// stays open or running
static void TestRestoreRefuses(void)
{
    KC_Terminal term, taken;
    char *text = NULL;
    size_t size = 0;
    CHECK(KC_TermInit(&term, 5, 20) && KC_TermSpawnCommand(&term, "sleep", "/", "sleep 100"));
    FILE *file = open_memstream(&text, &size);
    CHECK(KC_TermSave(&term, file));
    fclose(file);
    // Cut before it says its processes: nothing to close
    file = fmemopen(text, 10, "r");
    CHECK(!KC_TermRestore(&taken, file) && taken.vt == NULL);
    fclose(file);
    CHECK(kill(term.pid, 0) == 0);
    // Not a child of this process
    char other[200];
    int length = snprintf(other, sizeof(other), "size 5 20\nfd -1\npid 1\nscreen 0\n\nterminal end\n");
    file = fmemopen(other, (size_t)length, "r");
    CHECK(!KC_TermRestore(&taken, file));
    fclose(file);
    // Keys of a newer version are left aside
    length = snprintf(other, sizeof(other), "size 5 20\nfuture 1 2 3\nscreen 2\nhi\nterminal end\n");
    file = fmemopen(other, (size_t)length, "r");
    CHECK(KC_TermRestore(&taken, file) && WaitText(&taken, "hi", 0));
    fclose(file);
    KC_TermClose(&taken);
    // Cut at its end: its process ends too
    file = fmemopen(text, size - 8, "r");
    CHECK(!KC_TermRestore(&taken, file));
    fclose(file);
    CHECK(kill(term.pid, 0) != 0);
    term.running = false;
    term.fd = -1;
    KC_TermClose(&term);
    free(text);
}

// The process of a terminal goes on across execve, also when the first
// executable does not start: it neither ends nor notices, and its exit comes
static const char *PROGRAM;

static void TestExec(void)
{
    char path[] = "/tmp/kc-test-handover-XXXXXX";
    int fd = mkstemp(path), status = -1;
    CHECK(fd >= 0);
    pid_t pid = fork();
    if (pid == 0) {
        KC_Terminal term;
        FILE *file = fdopen(fd, "wb");
        if (!KC_TermInit(&term, 10, 40)) _exit(10);
        if (!KC_TermSpawnCommand(&term, "read", "/", "trap 'echo hangup' HUP; echo before; read a; echo \"got:$a\"; exit 7")) _exit(11);
        if (!WaitText(&term, "before", 5)) _exit(12);
        if (!KC_TermSave(&term, file) || fclose(file) != 0) _exit(13);
        KC_TermInherit(&term);
        execl("/no/such/executable", "none", (char *)NULL);
        execl("/proc/self/exe", PROGRAM, "take", path, (char *)NULL);
        _exit(14);
    }
    close(fd);
    CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    unlink(path);
}

static int TakenMain(const char *path)
{
    KC_Terminal term;
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL && KC_TermRestore(&term, file));
    if (failures) return 1;
    CHECK(term.running && strcmp(term.title, "read") == 0);
    CHECK(WaitText(&term, "before", 0));
    KC_TermPaste(&term, "hi\n");
    WaitExit(&term, 5);
    CHECK(WaitText(&term, "got:hi", 0) && !WaitText(&term, "hangup", 0));
    CHECK(!term.running && term.exit_status == 7);
    KC_TermClose(&term);
    return failures ? 1 : 0;
}

int main(int argc, char **argv)
{
    PROGRAM = argv[0];
    if (argc == 3 && strcmp(argv[1], "take") == 0) return TakenMain(argv[2]);
    TestOutputAndColor();
    TestSyntaxColors();
    TestExitStatusAndDirectory();
    TestEnvironmentInherited();
    TestScrollback();
    TestKeyboardInput();
    TestPaste();
    TestResize();
    TestStopProcessGroup();
    TestFullScreenProgram();
    TestSaveAnywhere();
    TestRestoreRefuses();
    TestExec();
    if (failures) { fprintf(stderr, "terminal: %d failure(s)\n", failures); return 1; }
    printf("terminal tests passed\n");
    return 0;
}
