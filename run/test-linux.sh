#!/bin/sh
# Builds and runs the tests of the modules that do not draw (tst/).
# They run real processes, files and directories in /tmp.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

sh run/build-libs.sh
mkdir -p bin/tests-linux

CFLAGS="-std=c99 -pedantic -Wall -Wextra -Werror -Wno-format-truncation -g -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700"
INCLUDES="-Isrc -Ilib/libvterm/include"

# The real IDE with scripted input (see tst/test_gui.c): raylib's input
# functions are wrapped at link time, as in ImKairos's tests. Its clock too
# (GetTime advances 1/60 s a frame, SetTargetFPS does nothing): frames do not
# wait for 60 FPS.
# A raylib of this checkout (bin/raylib), or of the one this worktree comes
# from, where the system has none
MAIN_DIR=$(dirname "$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || echo "$ROOT_DIR/.git")")
for dir in "$ROOT_DIR" "$MAIN_DIR"; do
    if ! pkg-config --exists raylib 2>/dev/null && [ -f "$dir/bin/raylib/lib/pkgconfig/raylib.pc" ]; then
        export PKG_CONFIG_PATH="$dir/bin/raylib/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
    fi
done
if ! pkg-config --exists raylib 2>/dev/null; then
    echo "raylib is required for the GUI test." >&2
    exit 1
fi
WRAP="-Wl,--wrap=GetMousePosition,--wrap=GetMouseWheelMove"
WRAP="$WRAP,--wrap=IsMouseButtonDown,--wrap=IsMouseButtonPressed,--wrap=IsMouseButtonReleased"
WRAP="$WRAP,--wrap=GetCharPressed,--wrap=IsKeyPressed,--wrap=IsKeyPressedRepeat,--wrap=IsKeyDown"
WRAP="$WRAP,--wrap=GetClipboardText,--wrap=SetClipboardText,--wrap=InitWindow,--wrap=CloseWindow"
WRAP="$WRAP,--wrap=SetTargetFPS,--wrap=GetTime,--wrap=GetFrameTime"

# Every test builds at once; the GUI test's build goes on while the module
# tests run
pids=""
for test in project terminal session; do
    # shellcheck disable=SC2086
    cc $CFLAGS $INCLUDES "tst/test_$test.c" bin/lib/libvterm.a -lutil \
        -o "bin/tests-linux/test-$test" &
    pids="$pids $!"
done
# shellcheck disable=SC2046,SC2086
cc $CFLAGS -Wno-unused-function -Wno-missing-field-initializers $INCLUDES -Ilib/imkairos/src -Ilib/imkairos \
    $(pkg-config --cflags raylib) tst/test_gui.c -o bin/tests-linux/test-gui \
    bin/lib/libvterm.a $(pkg-config --libs raylib) -Wl,-rpath,"$(pkg-config --variable=libdir raylib)" \
    $WRAP -lutil -lm -pthread &
gui_pid=$!
for pid in $pids; do wait "$pid"; done

for test in project terminal session; do
    "bin/tests-linux/test-$test"
done
wait "$gui_pid"

# Headless in gamescope when there is one (no window, the real keyboard and
# mouse are not taken); it does not return the exit code, so a file does
if [ -z "${TEST_VISIBLE:-}" ] && command -v gamescope >/dev/null 2>&1; then
    STATUS=bin/tests-linux/test-gui.status
    rm -f "$STATUS"
    gamescope --backend headless -W 1280 -H 800 -- sh -c \
        'bin/tests-linux/test-gui > bin/tests-linux/test-gui.out; echo $? > bin/tests-linux/test-gui.status' \
        2> bin/tests-linux/test-gui.log || true
    grep -E "FAIL|passed" bin/tests-linux/test-gui.out || true
    [ "$(cat "$STATUS" 2>/dev/null)" = "0" ] || { cat bin/tests-linux/test-gui.out; exit 1; }
else
    bin/tests-linux/test-gui
fi
