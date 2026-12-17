add_executable(boot0 boot0.S)
target_compile_options(boot0 PRIVATE -m32)
target_link_options(boot0 PRIVATE
    -m32
    -nostdlib
    -Wl,-m,elf_i386
    -Wl,-Ttext,0x7c00
    -Wl,--oformat,binary
    -Wl,-e,_start
)
