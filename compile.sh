#!/bin/bash
set -euo pipefail

mkdir -p bin

gcc \
    "$@" \
    -Wall \
    -Wno-unused-function \
    $(sdl2-config --cflags) \
    -O2 \
    -g \
    -rdynamic \
    -std=c99 \
    -o bin/bugs \
    src/*.c \
    $(sdl2-config --libs)
