#!/bin/sh
# Installs dictation (the Talk buttons) once for every checkout and every ship:
# whisper.cpp, built as one program, and its multilingual `small` model (190 MB),
# in ~/.local/share/kairos-commander/voice. Apart from the project: its build
# never builds it, and when it is there this does nothing. Its sources and build
# are kept in ~/.cache/kairos-commander/voice-build; delete the installation to
# do it again. Needs git, cmake, a C++ compiler and curl.
# With Vulkan's headers and glslc (VSCodium's Flatpak has them) it runs on the
# GPU: about 2 s for what takes 10 on the Steam Deck's CPU. One built for the
# CPU only is built again when they are there.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

VERSION=v1.9.6
MODEL=ggml-small-q5_1.bin
MODEL_SHA256=ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb
SPIRV_HEADERS=vulkan-sdk-1.4.357.0

# Where: given by the host when this runs inside the Flatpak, whose own
# XDG directories are other ones
OUT=${1:-${XDG_DATA_HOME:-$HOME/.local/share}/kairos-commander/voice}
WORK=${2:-${XDG_CACHE_HOME:-$HOME/.cache}/kairos-commander/voice-build}

# The compiler's part: whisper-cli and its backend in $WORK/out
build() {
    GPU=OFF
    if command -v glslc >/dev/null 2>&1 && [ -f /usr/include/vulkan/vulkan.h ]; then GPU=ON; fi
    [ -d "$WORK/src" ] || git -c advice.detachedHead=false clone --depth 1 --branch "$VERSION" \
        https://github.com/ggml-org/whisper.cpp "$WORK/src"
    PREFIX= INCLUDE=
    if [ "$GPU" = ON ]; then
        # Vulkan's backend wants SPIRV-Headers, only headers: installed beside it
        [ -d "$WORK/spirv" ] || git -c advice.detachedHead=false clone --depth 1 --branch "$SPIRV_HEADERS" \
            https://github.com/KhronosGroup/SPIRV-Headers "$WORK/spirv"
        cmake -S "$WORK/spirv" -B "$WORK/spirv-build" -DCMAKE_INSTALL_PREFIX="$WORK/spirv-install" -DSPIRV_HEADERS_ENABLE_TESTS=OFF
        cmake --install "$WORK/spirv-build"
        PREFIX="$WORK/spirv-install"
        INCLUDE="-I$PREFIX/include"     # Its CMake target does not reach every file
    fi
    cmake -S "$WORK/src" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
        -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_SERVER=OFF -DGGML_OPENMP=OFF -DGGML_VULKAN="$GPU" \
        -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_CXX_FLAGS="$INCLUDE" -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
    cmake --build "$WORK/build" --target whisper-cli -j "$(nproc)"
    mkdir -p "$WORK/out"
    cp "$WORK/build/bin/whisper-cli" "$WORK/out/whisper-cli"
    echo "$GPU" > "$WORK/out/backend"
}
if [ "${3:-}" = build ]; then build; exit 0; fi

mkdir -p "$OUT" "$WORK"
# An installation of before, in this checkout's bin/voice: moved, not built again
for FILE in whisper-cli model.bin backend; do
    if [ ! -e "$OUT/$FILE" ] && [ -f "bin/voice/$FILE" ] && [ ! -L "bin/voice/$FILE" ]; then mv "bin/voice/$FILE" "$OUT/$FILE"; fi
done

# SteamOS has no compiler: the one of VSCodium's Flatpak, when it is there
FLATPAK=
if ! command -v cmake >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    FLATPAK=com.vscodium.codium
fi
can_gpu() {
    if [ -n "$FLATPAK" ]; then flatpak run --command=sh "$FLATPAK" -c 'command -v glslc >/dev/null && [ -f /usr/include/vulkan/vulkan.h ]'
    else command -v glslc >/dev/null 2>&1 && [ -f /usr/include/vulkan/vulkan.h ]; fi
}
if [ ! -x "$OUT/whisper-cli" ] || { [ "$(cat "$OUT/backend" 2>/dev/null)" != ON ] && can_gpu; }; then
    if [ -n "$FLATPAK" ]; then flatpak run --filesystem="$WORK" --filesystem="$ROOT_DIR" --command=sh --cwd="$ROOT_DIR" "$FLATPAK" run/build-voice.sh "$OUT" "$WORK" build
    else build; fi
    # Into its place at once: the IDE may be running the old one
    cp "$WORK/out/whisper-cli" "$OUT/whisper-cli.new"
    mv "$OUT/whisper-cli.new" "$OUT/whisper-cli"
    cp "$WORK/out/backend" "$OUT/backend"
fi

if [ ! -f "$OUT/model.bin" ]; then
    curl -fL --retry 3 -o "$OUT/model.part" "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/$MODEL"
    echo "$MODEL_SHA256  $OUT/model.part" | sha256sum -c -
    mv "$OUT/model.part" "$OUT/model.bin"
fi
echo "Voice installed in $OUT (GPU: $(cat "$OUT/backend" 2>/dev/null || echo OFF))"
