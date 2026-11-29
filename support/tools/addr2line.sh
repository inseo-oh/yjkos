#!/bin/sh
# It's addr2line

if [ $# -lt 1 ]; then
    echo "Usage: addr2line.sh [address]"
    exit 1
fi

addr2line $1 -e out/i386/bootroot/boot/yjkernel-nostrip