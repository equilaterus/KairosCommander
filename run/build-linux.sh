#!/bin/sh
# Builds bin/dbg-linux/kairos-commander: one translation unit (src/main.c)
# that includes every module, as ImKairos does.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"
sh run/build-modules.sh

# SteamOS has no compiler: the one of VSCodium's Flatpak, when it is there
if ! command -v cc >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    exec flatpak run --command=sh --cwd="$ROOT_DIR" com.vscodium.codium run/build-linux.sh
fi
# A raylib of this checkout (bin/raylib), or of the one this worktree comes
# from, where the system has none
MAIN_DIR=$(dirname "$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || echo "$ROOT_DIR/.git")")
for dir in "$ROOT_DIR" "$MAIN_DIR"; do
    if ! pkg-config --exists raylib 2>/dev/null && [ -f "$dir/bin/raylib/lib/pkgconfig/raylib.pc" ]; then
        export PKG_CONFIG_PATH="$dir/bin/raylib/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
    fi
done
if ! pkg-config --exists raylib 2>/dev/null; then
    echo "raylib 5.5 is required (pkg-config package: raylib)." >&2
    exit 1
fi

sh run/build-libs.sh
mkdir -p bin/dbg-linux

# Put in place once it is whole: a build that fails leaves the last one
OUT=bin/dbg-linux/kairos-commander
# shellcheck disable=SC2046
cc -std=c99 -pedantic -Wall -Wextra -Werror -Wno-unused-function -Wno-format-truncation -g -ggdb \
    -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700 \
    src/main.c -o "$OUT.new" \
    -Isrc -Ilib/libvterm/include -Ilib/imkairos/src -Ilib/imkairos \
    $(pkg-config --cflags raylib) \
    bin/lib/libvterm.a $(pkg-config --libs raylib) \
    -Wl,-rpath,"$(pkg-config --variable=libdir raylib)" -lutil -lm -pthread
mv -f "$OUT.new" "$OUT"
