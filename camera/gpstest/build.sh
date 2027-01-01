#!/bin/sh
# Builds build/gpstest for the camera. Needs zig as a cross compiler:
#   python3 -m pip install ziglang==0.17.1
# or set ZIG to another zig command.
set -eu
cd "$(dirname "$0")"
: "${ZIG:=python3 -m ziglang}"
cc="$ZIG cc -target arm-linux-gnueabi -mcpu=arm1136j_s -marm -Os -nostdlib -fno-builtin -fno-stack-protector -fno-sanitize=all -fno-unwind-tables -fno-asynchronous-unwind-tables"
mkdir -p build
$cc -w -shared -Wl,-soname,libc.so.6 -o build/libc.so stubs_libc.c
$cc -w -shared -Wl,-soname,libosal_uipc.so -o build/libosal_uipc.so stubs_osal.c
$cc -Wall -Wextra -no-pie -s -Wl,--hash-style=sysv -Wl,--dynamic-linker=/lib/ld-linux.so.3 \
    -o build/gpstest start.S gpstest.c build/libosal_uipc.so build/libc.so
ls -l build/gpstest
