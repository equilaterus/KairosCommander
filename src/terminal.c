#define _DEFAULT_SOURCE
#define _XOPEN_SOURCE 600
#include "terminal.h"

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

static KC_TermLine *kc_terminal_current(KC_Terminal *terminal)
{
    int index;
    if (terminal->line_count == 0) {
        terminal->line_count = 1;
        terminal->lines[terminal->line_start].color = terminal->color;
    }
    index = (terminal->line_start + terminal->line_count - 1) % KC_TERM_LINES;
    return &terminal->lines[index];
}

static void kc_terminal_newline(KC_Terminal *terminal)
{
    int index;
    if (terminal->line_count < KC_TERM_LINES) {
        index = (terminal->line_start + terminal->line_count) % KC_TERM_LINES;
        terminal->line_count++;
    } else {
        terminal->line_start = (terminal->line_start + 1) % KC_TERM_LINES;
        index = (terminal->line_start + terminal->line_count - 1) % KC_TERM_LINES;
    }
    memset(&terminal->lines[index], 0, sizeof(terminal->lines[index]));
    terminal->lines[index].color = terminal->color;
}

static void kc_terminal_sgr(KC_Terminal *terminal)
{
    char parameters[sizeof(terminal->ansi)];
    char *cursor, *next;
    int code;
    memcpy(parameters, terminal->ansi, terminal->ansi_length);
    parameters[terminal->ansi_length] = '\0';
    cursor = parameters;
    do {
        next = strchr(cursor, ';');
        if (next != NULL) *next++ = '\0';
        code = cursor[0] == '\0' ? 0 : atoi(cursor);
        if (code == 0 || code == 39) terminal->color = KC_TERM_DEFAULT;
        else if (code >= 30 && code <= 37) terminal->color = (KC_TermColor)(KC_TERM_BLACK + code - 30);
        else if (code >= 90 && code <= 97) terminal->color = (KC_TermColor)(KC_TERM_BLACK + code - 90);
        cursor = next;
    } while (cursor != NULL);
}

static void kc_terminal_feed(KC_Terminal *terminal, const char *bytes, size_t size)
{
    for (size_t i = 0; i < size; i++) {
        unsigned char byte = (unsigned char)bytes[i];
        KC_TermLine *line;
        if (terminal->ansi_state == 1) {
            if (byte == '[') {
                terminal->ansi_state = 2;
                terminal->ansi_length = 0;
            } else terminal->ansi_state = 0;
            continue;
        }
        if (terminal->ansi_state == 2) {
            if ((byte >= '0' && byte <= '9') || byte == ';' || byte == '?') {
                if (terminal->ansi_length + 1 < sizeof(terminal->ansi))
                    terminal->ansi[terminal->ansi_length++] = (char)byte;
                continue;
            }
            if (byte == 'm') kc_terminal_sgr(terminal);
            terminal->ansi_state = 0;
            terminal->ansi_length = 0;
            continue;
        }
        if (byte == 0x1b) { terminal->ansi_state = 1; continue; }
        line = kc_terminal_current(terminal);
        if (byte == '\n') { kc_terminal_newline(terminal); continue; }
        /* PTYs normally emit CRLF. Ignoring CR keeps completed lines intact;
           full cursor-addressed programs are intentionally outside this MVP. */
        if (byte == '\r') continue;
        if (byte == '\b' || byte == 0x7f) {
            if (line->length > 0) line->text[--line->length] = '\0';
            continue;
        }
        if (byte == '\t') {
            int spaces = 4 - (int)(line->length % 4);
            while (spaces-- > 0 && line->length + 1 < KC_TERM_LINE_CAP)
                line->text[line->length++] = ' ';
            line->text[line->length] = '\0';
            continue;
        }
        if (byte < 0x20) continue;
        if (line->length == 0) line->color = terminal->color;
        if (line->length + 1 < KC_TERM_LINE_CAP) {
            line->text[line->length++] = (char)byte;
            line->text[line->length] = '\0';
        }
    }
}

void kc_terminal_init(KC_Terminal *terminal)
{
    memset(terminal, 0, sizeof(*terminal));
    terminal->fd = -1;
    terminal->pid = -1;
    terminal->exit_status = -1;
    terminal->color = KC_TERM_DEFAULT;
}

bool kc_terminal_spawn(KC_Terminal *terminal, const char *title,
                       const char *command, const char *cwd, int rows, int cols)
{
    struct winsize window = { .ws_row = (unsigned short)rows, .ws_col = (unsigned short)cols };
    pid_t pid;
    if (terminal->running) return false;
    kc_terminal_close(terminal);
    kc_terminal_init(terminal);
    snprintf(terminal->title, sizeof(terminal->title), "%s", title);
    snprintf(terminal->command, sizeof(terminal->command), "%s", command);
    snprintf(terminal->cwd, sizeof(terminal->cwd), "%s", cwd);
    pid = forkpty(&terminal->fd, NULL, NULL, &window);
    if (pid < 0) { terminal->fd = -1; return false; }
    if (pid == 0) {
        setpgid(0, 0);
        if (chdir(cwd) != 0) _exit(126);
        setenv("TERM", "xterm-256color", 0);
        execl("/bin/sh", "sh", "-lc", command, (char *)NULL);
        _exit(127);
    }
    terminal->pid = pid;
    terminal->running = true;
    fcntl(terminal->fd, F_SETFL, fcntl(terminal->fd, F_GETFL) | O_NONBLOCK);
    return true;
}

void kc_terminal_poll(KC_Terminal *terminal)
{
    char buffer[4096];
    ssize_t count;
    int status;
    pid_t result;
    if (terminal->fd >= 0) {
        while ((count = read(terminal->fd, buffer, sizeof(buffer))) > 0)
            kc_terminal_feed(terminal, buffer, (size_t)count);
        if (count == 0 || (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EIO)) {
            close(terminal->fd);
            terminal->fd = -1;
        }
    }
    if (!terminal->running) return;
    result = waitpid(terminal->pid, &status, WNOHANG);
    if (result == terminal->pid) {
        terminal->running = false;
        terminal->exit_status = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
        if (terminal->fd >= 0) {
            while ((count = read(terminal->fd, buffer, sizeof(buffer))) > 0)
                kc_terminal_feed(terminal, buffer, (size_t)count);
            close(terminal->fd);
            terminal->fd = -1;
        }
    }
}

bool kc_terminal_write(KC_Terminal *terminal, const char *bytes, size_t size)
{
    size_t offset = 0;
    if (!terminal->running || terminal->fd < 0) return false;
    while (offset < size) {
        ssize_t written = write(terminal->fd, bytes + offset, size - offset);
        if (written > 0) offset += (size_t)written;
        else if (written < 0 && errno == EINTR) continue;
        else return false;
    }
    return true;
}

bool kc_terminal_resize(KC_Terminal *terminal, int rows, int cols)
{
    struct winsize window = { .ws_row = (unsigned short)rows, .ws_col = (unsigned short)cols };
    if (terminal->fd < 0 || rows <= 0 || cols <= 0) return false;
    return ioctl(terminal->fd, TIOCSWINSZ, &window) == 0;
}

void kc_terminal_stop(KC_Terminal *terminal)
{
    if (!terminal->running) return;
    if (kill(-terminal->pid, SIGTERM) != 0) kill(terminal->pid, SIGTERM);
}

void kc_terminal_close(KC_Terminal *terminal)
{
    if (terminal->running) kc_terminal_stop(terminal);
    if (terminal->fd >= 0) close(terminal->fd);
    terminal->fd = -1;
}

const KC_TermLine *kc_terminal_line(const KC_Terminal *terminal, int index)
{
    if (index < 0 || index >= terminal->line_count) return NULL;
    return &terminal->lines[(terminal->line_start + index) % KC_TERM_LINES];
}

size_t kc_terminal_copy_text(const KC_Terminal *terminal, char *output, size_t capacity)
{
    size_t used = 0;
    if (capacity == 0) return 0;
    for (int i = 0; i < terminal->line_count; i++) {
        const KC_TermLine *line = kc_terminal_line(terminal, i);
        size_t available = capacity - used - 1;
        size_t length = line->length < available ? line->length : available;
        memcpy(output + used, line->text, length);
        used += length;
        if (i + 1 < terminal->line_count && used + 1 < capacity) output[used++] = '\n';
        if (used + 1 >= capacity) break;
    }
    output[used] = '\0';
    return used;
}
