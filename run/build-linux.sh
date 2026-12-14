#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

mkdir -p bin/dbg-linux

if pkg-config --exists raylib 2>/dev/null; then
    RAYLIB_CFLAGS=$(pkg-config --cflags raylib)
    RAYLIB_LIBS=$(pkg-config --libs raylib)
    RAYLIB_LIBDIR=$(pkg-config --variable=libdir raylib)
else
    echo "raylib 5.5 is required (pkg-config package: raylib)." >&2
    exit 1
fi

# shellcheck disable=SC2086
cc -std=c99 -pedantic -Wall -Wextra -Werror -Wno-unused-function -g -ggdb \
    src/main.c src/kc.c src/layout.c src/terminal.c -o bin/dbg-linux/kairos-commander \
    -Isrc -Ilib/imkairos/src -Ilib/imkairos $RAYLIB_CFLAGS \
    $RAYLIB_LIBS -Wl,-rpath,"$RAYLIB_LIBDIR" -lutil -lm -pthread
