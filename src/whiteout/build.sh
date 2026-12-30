#!/bin/sh
# whiteout.dll (MSYS2 clang)
set -e
cd "$(dirname "$0")"; PATH=/c/msys64/ucrt64/bin:$PATH
clang -O2 -Wall -Wextra -shared -static -s -o whiteout.dll whiteout.c
