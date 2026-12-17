set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR i386)

set(TOOLCHAIN_BINDIR "${CMAKE_CURRENT_LIST_DIR}/../../toolchan/bin" CACHE PATH
    "Directory containing the i386-elf toolchain")

set(CMAKE_ASM_COMPILER "${TOOLCHAIN_BINDIR}/i386-elf-gcc" CACHE FILEPATH
    "i386-elf assembler driver")
set(CMAKE_C_COMPILER "${TOOLCHAIN_BINDIR}/i386-elf-gcc" CACHE FILEPATH
    "i386-elf C compiler")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN_BINDIR}/i386-elf-g++" CACHE FILEPATH
    "i386-elf C++ compiler")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
