set(YJKOS_USER_LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/support/build/user.ld")

add_executable(yjkos
    cmd_parser.cc
    command/cd.cc
    command/dir.cc
    command/main.cc
    command/reboot.cc
    disk.cc
    disk_ata.cc
    fs.cc
    fs_fat.cc
    heap.cc
    kapi.cc
    kbd.cc
    main.cc
    ps2.cc
    stkguard.cc
    system.cc
    term.cc
    msg.cc
    ${YJKOS_TBOX_SOURCES}
)

yjkos_configure_target(yjkos)
target_compile_options(yjkos PRIVATE -fstack-protector-all)

target_link_options(yjkos PRIVATE
    "-Wl,-T,${YJKOS_USER_LINKER_SCRIPT}"
)
set_property(TARGET yjkos APPEND PROPERTY LINK_DEPENDS "${YJKOS_USER_LINKER_SCRIPT}")
yjkos_strip_target(yjkos)
