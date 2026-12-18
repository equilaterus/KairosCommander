#!/bin/sh
# Builds and runs the tests of the modules that do not draw (tst/).
# They run real processes, files and directories in /tmp.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"
sh run/build-modules.sh

# SteamOS has no compiler: the one of VSCodium's Flatpak, as run/build-linux.sh
if ! command -v cc >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    exec flatpak run --command=sh --cwd="$ROOT_DIR" --env=TEST_VISIBLE="${TEST_VISIBLE:-}" com.vscodium.codium run/test-linux.sh
fi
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
WRAP="$WRAP,--wrap=IsGamepadAvailable,--wrap=GetGamepadAxisMovement,--wrap=IsGamepadButtonPressed,--wrap=BeginScissorMode,--wrap=EndDrawing"

# Every test builds at once; the GUI test's build goes on while the module
# tests run
pids=""
for test in project check terminal session git backlog gamepad; do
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

for test in project check terminal session git backlog gamepad; do
    "bin/tests-linux/test-$test"
done
wait "$gui_pid"

# Never a window on the desktop, it would take the focus: headless in gamescope
# (the host's, from a Flatpak) or in Xvfb; TEST_VISIBLE=1 shows it.
# gamescope does not return the exit code, so a file does
HOST=""
[ -n "${FLATPAK_ID:-}" ] && HOST="flatpak-spawn --host --directory=$ROOT_DIR"
if [ -n "${TEST_VISIBLE:-}" ]; then
    bin/tests-linux/test-gui
elif $HOST sh -c "command -v gamescope" >/dev/null 2>&1; then
    STATUS=bin/tests-linux/test-gui.status
    rm -f "$STATUS"
    $HOST gamescope --backend headless -W 1280 -H 800 -- sh -c \
        'bin/tests-linux/test-gui > bin/tests-linux/test-gui.out; echo $? > bin/tests-linux/test-gui.status' \
        2> bin/tests-linux/test-gui.log || true
    grep -E "FAIL|passed" bin/tests-linux/test-gui.out || true
    [ "$(cat "$STATUS" 2>/dev/null)" = "0" ] || { cat bin/tests-linux/test-gui.out; exit 1; }
elif command -v xvfb-run >/dev/null 2>&1; then
    # No window manager there: without the fullscreen checks
    KC_TEST_NO_MANAGER=1 xvfb-run -a -s "-screen 0 1280x800x24" bin/tests-linux/test-gui
else
    echo "The GUI test needs gamescope or xvfb-run to run without a window (TEST_VISIBLE=1 shows it)." >&2
    exit 1
fi
