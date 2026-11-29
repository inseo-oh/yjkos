#!/bin/sh
# Connects to GDB stub running on QEMU

IP=localhost
if [ ! -z $1 ]; then
    IP=$1
fi
echo "Using IP address: "$IP
KBINARY=out/i386/bootroot/boot/yjkernel-nostrip
GDB=toolchain/bin/i386-elf-gdb
$GDB -ex "target remote $IP:1234" $KBINARY
