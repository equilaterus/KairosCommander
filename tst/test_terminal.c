#define _DEFAULT_SOURCE
#include "terminal.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    KC_Terminal terminal;
    char output[4096];
    kc_terminal_init(&terminal);
    assert(kc_terminal_spawn(&terminal, "test", "printf '\\033[31mred\\033[0m\\n'; exit 7", "/tmp", 24, 80));
    for (int i = 0; i < 200 && terminal.running; i++) {
        kc_terminal_poll(&terminal);
        usleep(10000);
    }
    kc_terminal_poll(&terminal);
    assert(!terminal.running);
    assert(terminal.exit_status == 7);
    kc_terminal_copy_text(&terminal, output, sizeof(output));
    assert(strstr(output, "red") != NULL);
    assert(strchr(output, '\033') == NULL);
    assert(kc_terminal_line(&terminal, 0)->color == KC_TERM_RED);
    kc_terminal_close(&terminal);
    printf("terminal tests passed\n");
    return 0;
}
