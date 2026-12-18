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
    dsh/diagsh.c
    dsh/reboot.c
    dsh/show.c
    elfload.c
    hal/i386/asm/entry.S
    hal/i386/asm/intr_ent.S
    hal/i386/core.c
    hal/i386/ctxsw.S
    hal/i386/gdt.c
    hal/i386/idt.c
    hal/i386/mmu.c
    hal/i386/pic.c
    hal/i386/pit.c
    hal/i386/serial.c
    hal/i386/stktrace.c
    hal/i386/thread.c
    hal/i386/trap.c
    handles.c
    heap.c
    kernel.c
    mem/pmm.c
    mem/vmm.c
    msg.c
    phys.c
    stkguard.c
    syscall.c
    tasks/mutex.c
    tasks/process.c
    tasks/sched.c
    tasks/thread.c
    thirdparty/libelf/src/elf.c
    thirdparty/libelf/src/elf32.c
    thirdparty/libelf/src/elf64.c
    traps.c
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
