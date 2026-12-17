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

int main(void)
{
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
    if (failures) { fprintf(stderr, "terminal: %d failure(s)\n", failures); return 1; }
    printf("terminal tests passed\n");
    return 0;
}
