#!/bin/sh
# Builds the vendored third-party C libraries into bin/lib (once; delete the
# directory to rebuild). Their own warnings are not ours to fix.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

OUT=bin/lib
mkdir -p "$OUT/obj/libvterm"
if [ ! -f "$OUT/libvterm.a" ]; then
    for source in lib/libvterm/src/*.c; do
        cc -std=c99 -O2 -w -Ilib/libvterm/include -c "$source" \
            -o "$OUT/obj/libvterm/$(basename "$source" .c).o"
    done
    ar rcs "$OUT/libvterm.a" "$OUT"/obj/libvterm/*.o
fi
