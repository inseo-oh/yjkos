#!/bin/sh

C_FILES=$(find src_kernel -name '*.c')
H_FILES=$(find src_kernel -name '*.h' ! -name 'PureDOOM.h')
clang-tidy $C_FILES $H_FILES
