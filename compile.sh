#!/bin/bash
set -euo pipefail

mkdir -p bin

gcc \
    -Wall \
    -Wno-unused-function \
    -o bin/bugs \
    src/*.c
