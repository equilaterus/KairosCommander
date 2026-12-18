#!/bin/sh
# Builds raylib 5.5, ImKairos's submodule lib/imkairos/3rd/raylib, into bin/raylib
# when the system has none (pkg-config raylib): static, X11 (XWayland under
# Wayland), as build-linux.sh looks for it. Once: delete bin/raylib to do it
# again. Needs cmake, a C compiler and the X11 and OpenGL headers.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

if pkg-config --exists raylib 2>/dev/null || [ -f bin/raylib/lib/pkgconfig/raylib.pc ]; then exit 0; fi
# The one of the main checkout serves a worktree too (build-linux.sh)
MAIN_DIR=$(dirname "$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || echo "$ROOT_DIR/.git")")
if [ -f "$MAIN_DIR/bin/raylib/lib/pkgconfig/raylib.pc" ]; then exit 0; fi

# SteamOS has no compiler: the one of VSCodium's Flatpak, when it is there
if ! command -v cmake >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    exec flatpak run --command=sh --cwd="$ROOT_DIR" com.vscodium.codium run/build-raylib.sh
fi

sh run/build-modules.sh
SOURCE=lib/imkairos/3rd/raylib
if [ ! -f "$SOURCE/CMakeLists.txt" ]; then
    echo "Submodule $SOURCE: not here yet, bringing it"
    REFERENCE="$(git rev-parse --path-format=absolute --git-common-dir)/modules/lib/imkairos/modules/lib/3rd/raylib"
    if [ -d "$REFERENCE" ]; then set -- --reference "$REFERENCE"; else set --; fi
    git -C lib/imkairos submodule update -q --init "$@" 3rd/raylib
fi

cmake -S "$SOURCE" -B bin/raylib/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$ROOT_DIR/bin/raylib" -DCMAKE_INSTALL_LIBDIR=lib \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_EXAMPLES=OFF -DPLATFORM=Desktop -DGLFW_BUILD_WAYLAND=OFF -DGLFW_BUILD_X11=ON
cmake --build bin/raylib/build -j "$(nproc)"
cmake --install bin/raylib/build
echo "raylib installed in $ROOT_DIR/bin/raylib"
