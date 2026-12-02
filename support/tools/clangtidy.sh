#!/bin/sh

C_FILES=$(find src_krnl -name '*.c')
H_FILES=$(find src_krnl -name '*.h' ! -name 'PureDOOM.h')
clang-tidy $C_FILES $H_FILES
