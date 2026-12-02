OUTPUT_FORMAT("binary")
ENTRY(_start)

LOAD_ADDR = 0x10000;

SECTIONS
{
    /* Real mode **************************************************************/

    /* boot0 loads boot1 at 0x1000:0 and enters at that offset. */
    . = 0;

    .text : AT(ADDR(.text) + LOAD_ADDR) ALIGN(4096) {
        KEEP(*(.text.entry))
        *_rm.o(.text .text.*)
    }
    .data : AT(ADDR(.data) + LOAD_ADDR) ALIGN(4096) {
        *_rm.o(.data .data.*)
    }
    .rodata : AT(ADDR(.rodata) + LOAD_ADDR) ALIGN(4096) {
        *_rm.o(.rodata .rodata.*)
    }
    .ctors : AT(ADDR(.ctors) + LOAD_ADDR) ALIGN(4) {
        __boot1_rm_ctors_begin__ = .;
        KEEP(*_rm.o(.ctors))
        KEEP(*_rm.o(.ctors.*))
        __boot1_rm_ctors_end__ = .;
    }
    .init_array : AT(ADDR(.init_array) + LOAD_ADDR) ALIGN(4) {
        __boot1_rm_init_array_begin__ = .;
        KEEP(*_rm.o(.init_array .init_array.*))
        __boot1_rm_init_array_end__ = .;
    }

    /* Protected mode *********************************************************/

    . = ALIGN(4096);
    . += LOAD_ADDR;

    .pm_text : AT(ADDR(.pm_text)) {
        *(EXCLUDE_FILE (*_rm.o) .text .text.*)
    }

    .pm_data ALIGN(4096) : AT(ADDR(.pm_data)) {
        *(EXCLUDE_FILE (*_rm.o) .data .data.*)
    }

    .pm_rodata ALIGN(4096) : AT(ADDR(.pm_rodata)) {
        *(EXCLUDE_FILE (*_rm.o) .rodata .rodata.*)
    }

    .pm_ctors ALIGN(4) : AT(ADDR(.pm_ctors)) {
        __boot1_pm_ctors_begin__ = .;
        KEEP(*(EXCLUDE_FILE (*_rm.o) .ctors))
        KEEP(*(EXCLUDE_FILE (*_rm.o) .ctors.*))
        __boot1_pm_ctors_end__ = .;
    }
    .pm_init_array ALIGN(4) : AT(ADDR(.pm_init_array)) {
        __boot1_pm_init_array_begin__ = .;
        KEEP(*(EXCLUDE_FILE (*_rm.o) .init_array .init_array.*))
        __boot1_pm_init_array_end__ = .;
    }

    .pm_bss ALIGN(4096) (NOLOAD) : AT(ADDR(.pm_bss)) {
        __boot1_pm_bss_begin__ = .;
        *(EXCLUDE_FILE (*_rm.o) .bss .bss.* COMMON)
        __boot1_pm_bss_end__ = .;
    }

    /* Real mode BSS **********************************************************/

    . = ALIGN(4096);
    . -= LOAD_ADDR;

    .bss : AT(ADDR(.bss) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        __boot1_rm_bss_begin__ = .;
        *_rm.o(.bss .bss.* COMMON)
        __boot1_rm_bss_end__ = .;
    }
    . = ALIGN(4096);
}
