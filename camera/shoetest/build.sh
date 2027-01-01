#!/bin/sh
# Builds build/shoetest for the camera. Same compiler as gpstest/build.sh.
set -eu
cd "$(dirname "$0")"
: "${ZIG:=python3 -m ziglang}"
mkdir -p build
$ZIG cc -target arm-linux-gnueabi -mcpu=arm1136j_s -marm -Os -Wall -Wextra -static -nostdlib \
    -fno-builtin -fno-stack-protector -fno-sanitize=all -fno-unwind-tables \
    -fno-asynchronous-unwind-tables -s -o build/shoetest shoetest.c
ls -l build/shoetest
