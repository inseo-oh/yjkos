#!/bin/sh
set -ue
gmake -f support/tools/bldtool.mk ARCH=i386
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=support/build/i386-elf.cmake
cmake --build build -j$(nproc)