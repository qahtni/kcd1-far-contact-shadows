#!/bin/bash
# Build KCDFarContactShadows.asi (x64, no C runtime). Needs mingw-w64.
# The image base is fixed: without it ld derives the base from the output path, so the binary would depend on where it is built.
set -eu
cd "$(dirname "$0")"
# GI=1: test build with the torch shadows for the voxel GI mod (needs lights/build_lights.py --gi first), into out/gi
O=out; [ "${GI:-0}" = 1 ] && O=out/gi && set -- -DFCS_GI_TEST
mkdir -p "$O"
x86_64-w64-mingw32-gcc -O2 -s -Wall -Wextra -Wno-unused-function -ffreestanding -fno-builtin -fno-stack-protector \
  -fasynchronous-unwind-tables -fno-tree-loop-distribute-patterns -fno-ident -fno-strict-aliasing -mno-stack-arg-probe \
  -shared -nostdlib -nostartfiles -Wl,-e,DllMain -Wl,--dynamicbase,--nxcompat,--high-entropy-va \
  -Wl,--no-insert-timestamp -Wl,--image-base,0x2a80b0000 "$@" -o "$O/KCDFarContactShadows.asi" kcd_farcontact.c -lkernel32
ls -l "$O/KCDFarContactShadows.asi"; sha256sum "$O/KCDFarContactShadows.asi"
x86_64-w64-mingw32-objdump -p "$O/KCDFarContactShadows.asi" | grep -E "DLL Name"
