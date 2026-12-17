set(YJKOS_BOOT1_LINKER_SCRIPT "${PROJECT_SOURCE_DIR}/support/build/boot1.ld")

add_executable(boot1
    boot1_rm.cc
    gdt_rm.cc
    entry_rm.S
    pm_entry.S
)

yjkos_configure_target(boot1)
target_include_directories(boot1 PRIVATE
    "${PROJECT_SOURCE_DIR}/src_boot/boot1/thirdparty"
)
target_compile_options(boot1 PRIVATE -fno-stack-protector)

set_source_files_properties(boot1_rm.cc gdt_rm.cc PROPERTIES
    COMPILE_OPTIONS "-m16"
)

target_link_options(boot1 PRIVATE
    "-Wl,-T,${YJKOS_BOOT1_LINKER_SCRIPT}"
)
set_property(TARGET boot1 APPEND PROPERTY LINK_DEPENDS "${YJKOS_BOOT1_LINKER_SCRIPT}")

