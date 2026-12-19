#!/bin/sh
set -ue
gmake -f support/tools/bldtool.mk ARCH=i386 -j$(nproc)
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=support/build/i386-elf.cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=1
cmake --build build -j$(nproc)
