ENTRY(hal_i386_kernelentry)

VIRTUAL_BASE     = 0xc0000000;

SECTIONS
{
    . = 0x10000;
    __HAL_I386_KERNEL_PHYSICAL_ADDR_BEGIN__ = .;

    .text.init : ALIGN(4096) {
        __init_text_begin__ = .;
        *(.multiboot)
        *(.text.init)
        __init_text_end__ = .;
    }
    .bss.init : ALIGN(4096) {
        *(.bss.init)
    }
    LOAD_ADDR_OFFSET = .;

    . = VIRTUAL_BASE;
    __HAL_I386_KERNEL_VIRTUAL_ADDR_BEGIN__ = .;
    __physaddr_kernel_begin__ = (. - VIRTUAL_BASE + LOAD_ADDR_OFFSET);

    .text : AT(ADDR(.text) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        __HAL_I386_KERNEL_TEXT_BEGIN__ = .;
        *(.text)
        *(.text.*)
        . = ALIGN(4096);
        __HAL_I386_KERNEL_TEXT_END__ = .;
    }
    .ctors : AT(ADDR(.ctors) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4) {
        __kernel_ctors_begin__ = .;
        KEEP(*(.ctors))
        KEEP(*(SORT(.ctors.*)))
        __kernel_ctors_end__ = .;
    }
    .init_array : AT(ADDR(.init_array) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4) {
        __kernel_init_array_begin__ = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __kernel_init_array_end__ = .;
    }
    .data : AT(ADDR(.data) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_BEGIN__ = .;
        *(.data.ro_after_early_init)
        . = ALIGN(4096);
        __HAL_I386_KERNEL_RO_AFTER_EARLY_INIT_END__ = .;
        *(.data)
        *(.data.*)
    }
    .rodata : AT(ADDR(.rodata) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        *(.rodata)
        *(.rodata.*)
    }
    .bss : AT(ADDR(.bss) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        *(.bss)
        *(.bss.*)
    }
    . = ALIGN(4096);
    __HAL_I386_KERNEL_VIRTUAL_ADDR_END__ = .;
    __HAL_I386_KERNEL_PHYSICAL_ADDR_END__ = (. - VIRTUAL_BASE + LOAD_ADDR_OFFSET);
}
