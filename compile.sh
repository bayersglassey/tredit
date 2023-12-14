#!/bin/bash
set -euo pipefail

log() {
    echo "=== $@" >&2
}

mkdir -p bin

main="bugs"
if test "$#" -ge 1
then
    main="$1"
    shift
fi
main_c="src/main/$main.c"
main_bin="bin/$main"

log "Compiling $main_c -> $main_bin"

test -f "$main_c" || {
    log "ERROR: couldn't find $main_c"
    log "Contents of src/main:"
    ls src/main >&2
    exit 1
}

gcc \
    "$@" \
    -Wall \
    -Werror \
    -Wno-unused-variable \
    -Wno-unused-function \
    -Wno-unused-but-set-variable \
    $(sdl2-config --cflags) \
    -O2 \
    -g \
    -rdynamic \
    -std=c99 \
    -o "$main_bin" \
    src/*.c \
    "$main_c" \
    $(sdl2-config --libs)

log "OK!"
