ENTRY(_start)

VIRTUAL_BASE     = 0x80000000;

SECTIONS
{
    . = 1M;
    LOAD_ADDR_OFFSET = .;

    . = VIRTUAL_BASE;

    .text : AT(ADDR(.text) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        *(.text)
        *(.text.*)
    }
    .ctors : AT(ADDR(.ctors) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4) {
        __user_ctors_begin__ = .;
        KEEP(*(.ctors))
        KEEP(*(SORT(.ctors.*)))
        __user_ctors_end__ = .;
    }
    .init_array : AT(ADDR(.init_array) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4) {
        __user_init_array_begin__ = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __user_init_array_end__ = .;
    }
    .data : AT(ADDR(.data) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        *(.data)
        *(.data.*)
    }
    .rodata : AT(ADDR(.rodata) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        *(.rodata)
        *(.rodata.*)
    }
    .bss : AT(ADDR(.bss) - VIRTUAL_BASE + LOAD_ADDR_OFFSET) ALIGN(4096) {
        . = ALIGN(4096);
        *(.bss)
        *(.bss.*)
    }
    . = ALIGN(4096);
}
