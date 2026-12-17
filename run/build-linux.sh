#!/bin/sh
# Builds bin/dbg-linux/kairos-commander: one translation unit (src/main.c)
# that includes every module, as ImKairos does.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

# A raylib of this checkout (bin/raylib), where the system has none
if ! pkg-config --exists raylib 2>/dev/null && [ -f bin/raylib/lib/pkgconfig/raylib.pc ]; then
    export PKG_CONFIG_PATH="$ROOT_DIR/bin/raylib/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
fi
if ! pkg-config --exists raylib 2>/dev/null; then
    echo "raylib 5.5 is required (pkg-config package: raylib)." >&2
    exit 1
fi

sh run/build-libs.sh
mkdir -p bin/dbg-linux

# shellcheck disable=SC2046
cc -std=c99 -pedantic -Wall -Wextra -Werror -Wno-unused-function -Wno-format-truncation -g -ggdb \
    -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700 \
    src/main.c -o bin/dbg-linux/kairos-commander \
    -Isrc -Ilib/libvterm/include -Ilib/imkairos/src -Ilib/imkairos \
    $(pkg-config --cflags raylib) \
    bin/lib/libvterm.a $(pkg-config --libs raylib) \
    -Wl,-rpath,"$(pkg-config --variable=libdir raylib)" -lutil -lm -pthread
