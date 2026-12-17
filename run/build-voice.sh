#!/bin/sh
# Installs dictation (New ship's Talk) in bin/voice: whisper.cpp, built here as
# one program, and its multilingual `small` model (190 MB). Once; delete
# bin/voice to do it again. Needs git, cmake, a C++ compiler and curl.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

VERSION=v1.9.6
MODEL=ggml-small-q5_1.bin
MODEL_SHA256=ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb
OUT=bin/voice
mkdir -p "$OUT"

if [ ! -x "$OUT/whisper-cli" ]; then
    [ -d "$OUT/src" ] || git -c advice.detachedHead=false clone --depth 1 --branch "$VERSION" \
        https://github.com/ggml-org/whisper.cpp "$OUT/src"
    cmake -S "$OUT/src" -B "$OUT/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
        -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_SERVER=OFF -DGGML_OPENMP=OFF \
        -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc"
    cmake --build "$OUT/build" --target whisper-cli -j "$(nproc)"
    cp "$OUT/build/bin/whisper-cli" "$OUT/whisper-cli"
fi

if [ ! -f "$OUT/model.bin" ]; then
    curl -fL --retry 3 -o "$OUT/model.part" "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/$MODEL"
    echo "$MODEL_SHA256  $OUT/model.part" | sha256sum -c -
    mv "$OUT/model.part" "$OUT/model.bin"
fi
echo "Voice installed in $OUT"
