#!/bin/sh
# zonepaint.nro, on Linux or WSL: ZIG=/path/to/zig sh build.sh
set -e
cd "$(dirname "$0")"
Z=${ZIG:-zig}
$Z cc -target arm-linux-gnueabi -mcpu=cortex_a9 -mfpu=vfpv3-d16 -mfloat-abi=softfp -ffp-contract=off -marm -O2 -fPIC -fvisibility=hidden -ffreestanding -fno-builtin -fno-math-errno -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -nostdlib -shared -Wl,-T,link.ld -Wl,--hash-style=sysv -Wl,--allow-shlib-undefined -Wl,-z,norelro -Wl,--strip-debug -o zonepaint.elf zonepaint.c hdr.S
python3 mknro.py zonepaint.elf zonepaint.nro
md5sum zonepaint.nro
