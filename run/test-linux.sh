#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT_DIR"
mkdir -p bin/tests-linux

CFLAGS="-std=c99 -pedantic -Wall -Wextra -Werror -g -Isrc"
cc $CFLAGS tst/test_core.c src/kc.c -o bin/tests-linux/test-core
cc $CFLAGS tst/test_terminal.c src/terminal.c -o bin/tests-linux/test-terminal -lutil

bin/tests-linux/test-core
bin/tests-linux/test-terminal
