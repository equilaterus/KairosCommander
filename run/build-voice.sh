#!/bin/sh
# Installs dictation (the Talk buttons) in bin/voice: whisper.cpp, built here as
# one program, and its multilingual `small` model (190 MB). Once; delete
# bin/voice to do it again. Needs git, cmake, a C++ compiler and curl.
# With Vulkan's headers and glslc (VSCodium's Flatpak has them) it runs on the
# GPU: about 2 s for what takes 10 on the Steam Deck's CPU. One built for the
# CPU only is built again when they are there.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

# SteamOS has no compiler: the one of VSCodium's Flatpak, when it is there
if ! command -v cmake >/dev/null 2>&1 && command -v flatpak >/dev/null 2>&1 \
    && flatpak info com.vscodium.codium >/dev/null 2>&1; then
    exec flatpak run --command=sh --cwd="$ROOT_DIR" com.vscodium.codium run/build-voice.sh
fi

VERSION=v1.9.6
MODEL=ggml-small-q5_1.bin
MODEL_SHA256=ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb
SPIRV_HEADERS=vulkan-sdk-1.4.357.0
OUT=bin/voice
mkdir -p "$OUT"

GPU=OFF
if command -v glslc >/dev/null 2>&1 && [ -f /usr/include/vulkan/vulkan.h ]; then GPU=ON; fi
BUILT=$(cat "$OUT/backend" 2>/dev/null || echo OFF)
if [ ! -x "$OUT/whisper-cli" ] || [ "$GPU" = ON -a "$BUILT" != ON ]; then
    [ -d "$OUT/src" ] || git -c advice.detachedHead=false clone --depth 1 --branch "$VERSION" \
        https://github.com/ggml-org/whisper.cpp "$OUT/src"
    PREFIX= INCLUDE=
    if [ "$GPU" = ON ]; then
        # Vulkan's backend wants SPIRV-Headers, only headers: installed beside it
        [ -d "$OUT/spirv" ] || git -c advice.detachedHead=false clone --depth 1 --branch "$SPIRV_HEADERS" \
            https://github.com/KhronosGroup/SPIRV-Headers "$OUT/spirv"
        cmake -S "$OUT/spirv" -B "$OUT/spirv-build" -DCMAKE_INSTALL_PREFIX="$ROOT_DIR/$OUT/spirv-install" -DSPIRV_HEADERS_ENABLE_TESTS=OFF
        cmake --install "$OUT/spirv-build"
        PREFIX="$ROOT_DIR/$OUT/spirv-install"
        INCLUDE="-I$PREFIX/include"     # Its CMake target does not reach every file
    fi
    cmake -S "$OUT/src" -B "$OUT/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
        -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_SERVER=OFF -DGGML_OPENMP=OFF -DGGML_VULKAN="$GPU" \
        -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_CXX_FLAGS="$INCLUDE" -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
    cmake --build "$OUT/build" --target whisper-cli -j "$(nproc)"
    # Into its place at once: the IDE may be running the old one
    cp "$OUT/build/bin/whisper-cli" "$OUT/whisper-cli.new"
    mv "$OUT/whisper-cli.new" "$OUT/whisper-cli"
    echo "$GPU" > "$OUT/backend"
fi

if [ ! -f "$OUT/model.bin" ]; then
    curl -fL --retry 3 -o "$OUT/model.part" "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/$MODEL"
    echo "$MODEL_SHA256  $OUT/model.part" | sha256sum -c -
    mv "$OUT/model.part" "$OUT/model.bin"
fi
echo "Voice installed in $OUT (GPU: $(cat "$OUT/backend"))"
