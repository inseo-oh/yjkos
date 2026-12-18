set(YJKOS_USER_LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/support/build/user.ld")

add_executable(yjkos
    cmd_parser.c
    command/cd.c
    command/dir.c
    command/main.c
    command/reboot.c
    disk.c
    disk_ata.c
    fs.c
    fs_fat.c
    heap.c
    kapi.c
    kbd.c
    main.c
    ps2.c
    stkguard.c
    system.c
    term.c
    msg.c
    ${YJKOS_TBOX_SOURCES}
)

yjkos_configure_target(yjkos)
target_compile_options(yjkos PRIVATE -fstack-protector-all)

target_link_options(yjkos PRIVATE
    "-Wl,-T,${YJKOS_USER_LINKER_SCRIPT}"
)
set_property(TARGET yjkos APPEND PROPERTY LINK_DEPENDS "${YJKOS_USER_LINKER_SCRIPT}")
yjkos_strip_target(yjkos)
