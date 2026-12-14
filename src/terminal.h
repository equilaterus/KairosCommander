#ifndef KC_TERMINAL_H
#define KC_TERMINAL_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#define KC_TERM_LINES     512
#define KC_TERM_LINE_CAP  512

typedef enum KC_TermColor {
    KC_TERM_DEFAULT,
    KC_TERM_BLACK,
    KC_TERM_RED,
    KC_TERM_GREEN,
    KC_TERM_YELLOW,
    KC_TERM_BLUE,
    KC_TERM_MAGENTA,
    KC_TERM_CYAN,
    KC_TERM_WHITE
} KC_TermColor;

typedef struct KC_TermLine {
    char text[KC_TERM_LINE_CAP];
    size_t length;
    KC_TermColor color;
} KC_TermLine;

typedef struct KC_Terminal {
    int fd;
    pid_t pid;
    bool running;
    int exit_status;
    KC_TermLine lines[KC_TERM_LINES];
    int line_start;
    int line_count;
    KC_TermColor color;
    int ansi_state;
    char ansi[32];
    size_t ansi_length;
    char title[64];
    char command[512];
    char cwd[4096];
} KC_Terminal;

void kc_terminal_init(KC_Terminal *terminal);
bool kc_terminal_spawn(KC_Terminal *terminal, const char *title,
                       const char *command, const char *cwd, int rows, int cols);
void kc_terminal_poll(KC_Terminal *terminal);
bool kc_terminal_write(KC_Terminal *terminal, const char *bytes, size_t size);
bool kc_terminal_resize(KC_Terminal *terminal, int rows, int cols);
void kc_terminal_stop(KC_Terminal *terminal);
void kc_terminal_close(KC_Terminal *terminal);
const KC_TermLine *kc_terminal_line(const KC_Terminal *terminal, int index);
size_t kc_terminal_copy_text(const KC_Terminal *terminal, char *output, size_t capacity);

#endif
