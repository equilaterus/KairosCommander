#!/bin/sh
# Builds and runs the tests of the modules that do not draw (tst/).
# They run real processes, files and directories in /tmp.
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"

sh run/build-libs.sh
mkdir -p bin/tests-linux

CFLAGS="-std=c99 -pedantic -Wall -Wextra -Werror -Wno-format-truncation -g -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700"
INCLUDES="-Isrc -Ilib/libvterm/include"

for test in document project terminal; do
    # shellcheck disable=SC2086
    cc $CFLAGS $INCLUDES "tst/test_$test.c" bin/lib/libvterm.a -lutil \
        -o "bin/tests-linux/test-$test"
done

for test in document project terminal; do
    "bin/tests-linux/test-$test"
done
