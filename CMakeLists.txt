cmake_minimum_required(VERSION 3.27)
project(YJKOS VERSION 0.0.0 LANGUAGES ASM C)
set(CMAKE_C_CLANG_TIDY "clang-tidy")

if(NOT DEFINED YJKOS_ARCH)
    set(YJKOS_ARCH i386 CACHE STRING "Target architecture")
endif()
set(YJKOS_TOOLCHAIN_BINDIR "${PROJECT_SOURCE_DIR}/toolchan/bin")
include("${PROJECT_SOURCE_DIR}/support/build/common.cmake")

set(YJKOS_GENERATED_INCLUDE_DIR "${CMAKE_BINARY_DIR}/generated/include")
file(MAKE_DIRECTORY "${YJKOS_GENERATED_INCLUDE_DIR}/kernel")
string(TIMESTAMP YJKOS_RELEASE "%y.%m.%d")
string(TIMESTAMP YJKOS_GENERATED_AT "%Y-%m-%d %H:%M:%S")
execute_process(
    COMMAND git describe --tags --dirty --always
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    OUTPUT_VARIABLE YJKOS_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE YJKOS_GIT_DESCRIBE_RESULT
)
if(NOT YJKOS_GIT_DESCRIBE_RESULT EQUAL 0)
    set(YJKOS_VERSION "unknown")
endif()
file(WRITE "${YJKOS_GENERATED_INCLUDE_DIR}/kernel/version.h"
    "// Generated automatically by root CMakeLists.txt (${YJKOS_GENERATED_AT})\n"
    "#pragma once\n\n"
    "#define YJKOS_RELEASE \"${YJKOS_RELEASE}\"\n"
    "#define YJKOS_VERSION \"${YJKOS_VERSION}\"\n"
)
include_directories(BEFORE "${YJKOS_GENERATED_INCLUDE_DIR}")

find_program(YJKOS_MAKE_EXECUTABLE NAMES make gmake REQUIRED)
find_program(YJKOS_MFORMAT_EXECUTABLE NAMES mformat REQUIRED)
find_program(YJKOS_MCOPY_EXECUTABLE NAMES mcopy REQUIRED)
find_program(YJKOS_MPARTITION_EXECUTABLE NAMES mpartition REQUIRED)
find_program(YJKOS_TRUNCATE_EXECUTABLE NAMES truncate REQUIRED)
find_program(YJKOS_QEMU_SYSTEM_I386_EXECUTABLE NAMES qemu-system-i386)

set(YJKOS_FLOPPY_IMAGE "${CMAKE_BINARY_DIR}/YJKOS_${YJKOS_ARCH}.img")
set(YJKOS_HARDDISK_IMAGE "${CMAKE_BINARY_DIR}/harddisk.img")
set(YJKOS_HARDDISK_MTOOLSRC "${CMAKE_BINARY_DIR}/harddisk.mtoolsrc")

file(GENERATE OUTPUT "${YJKOS_HARDDISK_MTOOLSRC}"
    CONTENT "drive c:\n  file=\"${YJKOS_HARDDISK_IMAGE}\"\n  partition=1\n"
)
file(GLOB_RECURSE YJKOS_HARDDISK_INPUTS CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/support/harddisk/*"
)


# subdirectories ===============================================================
add_subdirectory(src_boot)
add_subdirectory(src_user)
add_subdirectory(src_krnl)

# floppy target ================================================================
add_custom_command(
    OUTPUT "${YJKOS_FLOPPY_IMAGE}"
    COMMAND "${YJKOS_MFORMAT_EXECUTABLE}" -C -i "${YJKOS_FLOPPY_IMAGE}" -f 1440 -B "$<TARGET_FILE:boot0>" ::
    COMMAND "${YJKOS_MCOPY_EXECUTABLE}" -i "${YJKOS_FLOPPY_IMAGE}" "$<TARGET_FILE:boot1>" ::/BOOT1.SYS
    COMMAND "${YJKOS_MCOPY_EXECUTABLE}" -i "${YJKOS_FLOPPY_IMAGE}" "$<TARGET_FILE:kernel_image>" ::/YJKERNEL.SYS
    DEPENDS boot0 boot1 kernel_image
    VERBATIM
)
add_custom_target(floppy ALL DEPENDS "${YJKOS_FLOPPY_IMAGE}")

# harddisk target ==============================================================
add_custom_command(
    OUTPUT "${YJKOS_HARDDISK_IMAGE}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${YJKOS_HARDDISK_IMAGE}"
    COMMAND "${YJKOS_TRUNCATE_EXECUTABLE}" -s 32M "${YJKOS_HARDDISK_IMAGE}"
    COMMAND "${CMAKE_COMMAND}" -E env "MTOOLSRC=${YJKOS_HARDDISK_MTOOLSRC}" "${YJKOS_MPARTITION_EXECUTABLE}" -I c:
    COMMAND "${CMAKE_COMMAND}" -E env "MTOOLSRC=${YJKOS_HARDDISK_MTOOLSRC}" "${YJKOS_MPARTITION_EXECUTABLE}" -c -b 2048 c:
    COMMAND "${CMAKE_COMMAND}" -E env "MTOOLSRC=${YJKOS_HARDDISK_MTOOLSRC}" "${YJKOS_MFORMAT_EXECUTABLE}" c:
    COMMAND "${CMAKE_COMMAND}" -E env "MTOOLSRC=${YJKOS_HARDDISK_MTOOLSRC}" "${YJKOS_MCOPY_EXECUTABLE}" -s support/harddisk c:/
    DEPENDS ${YJKOS_HARDDISK_INPUTS} "${YJKOS_HARDDISK_MTOOLSRC}"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    VERBATIM
)
add_custom_target(harddisk DEPENDS "${YJKOS_HARDDISK_IMAGE}")

# run target ===================================================================
if(YJKOS_QEMU_SYSTEM_I386_EXECUTABLE)
    add_custom_target(run
        COMMAND "${YJKOS_QEMU_SYSTEM_I386_EXECUTABLE}"
                -s
                -drive "file=${YJKOS_FLOPPY_IMAGE},format=raw,if=floppy"
                -drive "file=${YJKOS_HARDDISK_IMAGE},format=raw,if=ide,index=0"
                -boot a
                -m 1M
                -no-reboot
                -no-shutdown
                -nographic
        DEPENDS floppy harddisk
        USES_TERMINAL
        VERBATIM
    )
else()
    add_custom_target(run
        COMMAND "${CMAKE_COMMAND}" -E echo "qemu-system-i386 was not found"
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )
endif()

# fmt target ===================================================================
file(GLOB YJKOS_FORMAT_ROOTS CONFIGURE_DEPENDS LIST_DIRECTORIES true
    "${PROJECT_SOURCE_DIR}/*"
)
list(FILTER YJKOS_FORMAT_ROOTS INCLUDE REGEX "^${PROJECT_SOURCE_DIR}/(include|src_[^/]+|support)$")

set(YJKOS_FORMAT_EXTENSIONS c h cc hh)
set(YJKOS_FORMAT_ROOT_PATTERNS)
foreach(YJKOS_EXTENSION IN LISTS YJKOS_FORMAT_EXTENSIONS)
    list(APPEND YJKOS_FORMAT_ROOT_PATTERNS "${PROJECT_SOURCE_DIR}/*.${YJKOS_EXTENSION}")
endforeach()
file(GLOB YJKOS_FORMAT_SOURCES CONFIGURE_DEPENDS ${YJKOS_FORMAT_ROOT_PATTERNS})

set(YJKOS_FORMAT_PATTERNS)
foreach(YJKOS_EXTENSION IN LISTS YJKOS_FORMAT_EXTENSIONS)
    foreach(YJKOS_FORMAT_ROOT IN LISTS YJKOS_FORMAT_ROOTS)
        list(APPEND YJKOS_FORMAT_PATTERNS "${YJKOS_FORMAT_ROOT}/*.${YJKOS_EXTENSION}")
    endforeach()
endforeach()
file(GLOB_RECURSE YJKOS_RECURSIVE_FORMAT_SOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false
    ${YJKOS_FORMAT_PATTERNS}
)
list(APPEND YJKOS_FORMAT_SOURCES ${YJKOS_RECURSIVE_FORMAT_SOURCES})
list(FILTER YJKOS_FORMAT_SOURCES EXCLUDE REGEX "/(\\.git|out|toolchan|build|thirdparty|third-party)/")
find_program(YJKOS_CLANG_FORMAT_EXECUTABLE NAMES clang-format)
if(YJKOS_CLANG_FORMAT_EXECUTABLE)
    add_custom_target(fmt
        COMMAND "${YJKOS_CLANG_FORMAT_EXECUTABLE}" -i ${YJKOS_FORMAT_SOURCES}
        VERBATIM
    )
else()
    add_custom_target(fmt
        COMMAND "${CMAKE_COMMAND}" -E echo "clang-format was not found"
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )
endif()
