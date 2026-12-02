#!/bin/sh

SOURCE_FILES=$(find src_krnl -type f \( -name '*.c' -o -name '*.cc' \) ! -path '*/thirdparty/*')
H_FILES=$(find src_krnl -type f \( -name '*.hh' -o -name '*.h' \) ! -path '*/thirdparty/*' ! -name 'PureDOOM.h')
clang-tidy $SOURCE_FILES $H_FILES
