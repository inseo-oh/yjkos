OUTPUT_FORMAT("binary")
ENTRY(_start)

LOAD_ADDR = 0x10000;

SECTIONS
{
    /* boot0 loads boot1 at 0x1000:0 and enters at that offset. */
    . = 0;

    .text : AT(ADDR(.text) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        KEEP(*(.text.entry))
        *(.text)
        *(.text.*)
    }
    .data : AT(ADDR(.data) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        *(.data)
        *(.data.*)
    }
    .rodata : AT(ADDR(.rodata) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        *(.rodata)
        *(.rodata.*)
    }
    .bss : AT(ADDR(.bss) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        *(.bss)
        *(.bss.*)
    }
    . = ALIGN(4096);
}
