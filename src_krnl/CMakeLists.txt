set(YJKOS_KERNEL_LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/support/build/kernel.ld")
set(YJKOS_USERSPACE_INIT_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/yjkos_init.o")

add_custom_command(
    OUTPUT "${YJKOS_USERSPACE_INIT_OBJECT}"
    COMMAND "${YJKOS_TOOLCHAIN_BINDIR}/i386-elf-objcopy"
            -I binary -O elf32-i386 -B i386
            --redefine-sym _binary_yjkos_start=_binary_yjkos_sys_start
            --redefine-sym _binary_yjkos_end=_binary_yjkos_sys_end
            yjkos "${YJKOS_USERSPACE_INIT_OBJECT}"
    DEPENDS yjkos
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src_user/yjkos"
    VERBATIM
)

set_source_files_properties("${YJKOS_USERSPACE_INIT_OBJECT}" PROPERTIES
    GENERATED TRUE
    EXTERNAL_OBJECT TRUE
)

add_executable(kernel_image
    dsh/diagsh.cc
    dsh/reboot.cc
    dsh/show.cc
    elfload.cc
    hal/i386/asm/entry.S
    hal/i386/asm/intr_ent.S
    hal/i386/core.cc
    hal/i386/ctxsw.S
    hal/i386/gdt.cc
    hal/i386/idt.cc
    hal/i386/mmu.cc
    hal/i386/pic.cc
    hal/i386/pit.cc
    hal/i386/serial.cc
    hal/i386/stktrace.cc
    hal/i386/thread.cc
    hal/i386/trap.cc
    handles.cc
    heap.cc
    kernel.cc
    mem/pmm.cc
    mem/vmm.cc
    msg.cc
    phys.cc
    stkguard.cc
    syscall.cc
    tasks/mutex.cc
    tasks/process.cc
    tasks/sched.cc
    tasks/thread.cc
    thirdparty/libelf/src/elf.c
    thirdparty/libelf/src/elf32.c
    thirdparty/libelf/src/elf64.c
    traps.cc
    "${YJKOS_USERSPACE_INIT_OBJECT}"
    ${YJKOS_TBOX_SOURCES}
)

add_dependencies(kernel_image yjkos)

yjkos_configure_target(kernel_image)
target_include_directories(kernel_image PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty"
    "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/libelf/include"
)

target_compile_definitions(kernel_image PRIVATE
    YJKERNEL_SOURCE
)

target_compile_options(kernel_image PRIVATE -fstack-protector-all)

target_link_options(kernel_image PRIVATE
    "-Wl,-T,${YJKOS_KERNEL_LINKER_SCRIPT}"
)
set_property(TARGET kernel_image APPEND PROPERTY LINK_DEPENDS "${YJKOS_KERNEL_LINKER_SCRIPT}")

set_target_properties(kernel_image PROPERTIES
    OUTPUT_NAME "yjkernel"
)

yjkos_strip_target(kernel_image)

add_custom_target(kernel ALL DEPENDS kernel_image)
