#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"
mkdir -p bin/tests-linux

CFLAGS="-std=c99 -pedantic -Wall -Wextra -Werror -g -Isrc"
cc $CFLAGS tst/test_core.c src/kc.c src/layout.c -o bin/tests-linux/test-core
cc $CFLAGS tst/test_terminal.c src/terminal.c -o bin/tests-linux/test-terminal -lutil

bin/tests-linux/test-core
bin/tests-linux/test-terminal

if pkg-config --exists raylib 2>/dev/null; then
    RAYLIB_CFLAGS=$(pkg-config --cflags raylib)
    RAYLIB_LIBS=$(pkg-config --libs raylib)
    RAYLIB_LIBDIR=$(pkg-config --variable=libdir raylib)
else
    echo "raylib is required for the real GUI tests." >&2
    exit 1
fi

WRAP="-Wl,--wrap=GetMousePosition,--wrap=GetMouseWheelMove"
WRAP="$WRAP,--wrap=IsMouseButtonDown,--wrap=IsMouseButtonPressed"
WRAP="$WRAP,--wrap=GetCharPressed,--wrap=IsKeyPressed,--wrap=IsKeyDown"
WRAP="$WRAP,--wrap=GetClipboardText,--wrap=SetClipboardText"

# shellcheck disable=SC2086
cc -std=c99 -pedantic -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-value -g \
    tst/test_docking_gui.c src/kc.c src/layout.c src/terminal.c \
    -o bin/tests-linux/test-docking-gui \
    -Isrc -Ilib/imkairos/src -Ilib/imkairos $RAYLIB_CFLAGS \
    $RAYLIB_LIBS -Wl,-rpath,"$RAYLIB_LIBDIR" $WRAP -lutil -lm -pthread

if [ -z "${TEST_VISIBLE:-}" ] && command -v gamescope >/dev/null 2>&1; then
    STATUS=bin/tests-linux/test-docking-gui.status
    rm -f "$STATUS"
    gamescope --backend headless -W 800 -H 450 -- sh -c \
        './bin/tests-linux/test-docking-gui; echo $? > bin/tests-linux/test-docking-gui.status' \
        2> bin/tests-linux/test-docking-gui.log || true
    if [ "$(cat "$STATUS" 2>/dev/null)" != "0" ]; then
        cat bin/tests-linux/test-docking-gui.log >&2
        exit 1
    fi
else
    bin/tests-linux/test-docking-gui
fi
