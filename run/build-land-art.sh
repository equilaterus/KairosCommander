#!/bin/sh
# Builds the wallpaper's art in assets/land from Codex's masters in
# assets/land/raw (run/land-art.c; docs/art.md, "Land"). New masters come from
# run/illustrate.sh with the prompts next to them.
set -eu
ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"
# SteamOS has no compiler: the one of VSCodium's Flatpak, when it is there
if ! command -v cc >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    exec flatpak run --command=sh --cwd="$ROOT_DIR" com.vscodium.codium run/build-land-art.sh
fi
MAIN_DIR=$(dirname "$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || echo "$ROOT_DIR/.git")")
for dir in "$ROOT_DIR" "$MAIN_DIR"; do
    if ! pkg-config --exists raylib 2>/dev/null && [ -f "$dir/bin/raylib/lib/pkgconfig/raylib.pc" ]; then
        export PKG_CONFIG_PATH="$dir/bin/raylib/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
    fi
done
mkdir -p bin
# shellcheck disable=SC2046
cc -std=c99 -O2 -Wall -Wextra -Werror -Wno-unused-function -D_DEFAULT_SOURCE run/land-art.c -o bin/land-art \
    -Isrc $(pkg-config --cflags raylib) $(pkg-config --libs raylib) -Wl,-rpath,"$(pkg-config --variable=libdir raylib)" -lm -pthread
bin/land-art
