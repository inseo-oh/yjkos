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
