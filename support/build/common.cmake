set(YJKOS_TBOX_SOURCES
    "${PROJECT_SOURCE_DIR}/src_tbox/assert.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/bitmap.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/c_api.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/heap.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/hum_size.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/list.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/memory.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/new.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/runtime.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/strdup.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/string.cc"
    "${PROJECT_SOURCE_DIR}/src_tbox/thirdparty/printf-4.2.1/printf.c"
    "${PROJECT_SOURCE_DIR}/src_tbox/vector.cc"
)

function(yjkos_configure_target target)
    target_include_directories(${target} PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "${PROJECT_SOURCE_DIR}/src_tbox/thirdparty"
        "${PROJECT_SOURCE_DIR}/toolchan/${YJKOS_ARCH}/include"
    )

    target_compile_definitions(${target} PRIVATE
        PRINTF_DISABLE_SUPPORT_FLOAT
        YJKERNEL_ARCH_I386
        YJKERNEL_ARCH_TRAP_COUNT=256
        $<$<COMPILE_LANGUAGE:ASM>:YJKERNEL_ASMFILE>
    )

    target_compile_options(${target} PRIVATE
        -m32
        -mgeneral-regs-only
        -mno-mmx
        -mno-sse
        -mno-sse2
        -mno-80387
        -Wall
        -Wextra
        -Werror
        -pedantic
        -ffreestanding
        -Wno-error=unused-function
        -Wno-error=unused-const-variable
        -g
        -O3
        -fno-omit-frame-pointer
        $<$<COMPILE_LANGUAGE:C>:-std=c11>
        $<$<COMPILE_LANGUAGE:CXX>:-std=c++98>
        $<$<COMPILE_LANGUAGE:CXX>:-D__STDC_LIMIT_MACROS>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-unwind-tables>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-asynchronous-unwind-tables>
    )

    target_link_options(${target} PRIVATE
        -m32
        -Wno-error=stringop-overflow
        -nostdlib
    )
    target_link_libraries(${target} PRIVATE gcc)
endfunction()

function(yjkos_strip_target target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${YJKOS_TOOLCHAIN_BINDIR}/i386-elf-strip" "$<TARGET_FILE:${target}>"
        VERBATIM
    )
endfunction()
