OUTPUT_FORMAT("binary")
ENTRY(_start)

LOAD_ADDR = 0x500;

SECTIONS
{
    /* Real mode **************************************************************/

    /* boot0 loads boot1 at 0x0050:0 and enters at that offset. */
    . = 0;

    .text : AT(ADDR(.text) + LOAD_ADDR) ALIGN(4096) {
        KEEP(*(.text.entry))
        *_rm.obj(.text .text.*)
        *_rm.cc.obj(.text .text.*)
    }
    .data : AT(ADDR(.data) + LOAD_ADDR) ALIGN(4096) {
        *_rm.obj(.data .data.*)
        *_rm.cc.obj(.data .data.*)
    }
    .rodata : AT(ADDR(.rodata) + LOAD_ADDR) ALIGN(4096) {
        *_rm.obj(.rodata .rodata.*)
        *_rm.cc.obj(.rodata .rodata.*)
    }
    .ctors : AT(ADDR(.ctors) + LOAD_ADDR) ALIGN(4) {
        __ctors_begin__ = .;
        KEEP(*_rm.obj(.ctors))
        KEEP(*_rm.obj(.ctors.*))
        KEEP(*_rm.cc.obj(.ctors))
        KEEP(*_rm.cc.obj(.ctors.*))
        __ctors_end__ = .;
    }
    .init_array : AT(ADDR(.init_array) + LOAD_ADDR) ALIGN(4) {
        __init_array_begin__ = .;
        KEEP(*_rm.obj(.init_array .init_array.*))
        KEEP(*_rm.cc.obj(.init_array .init_array.*))
        __init_array_end__ = .;
    }

    /* Protected mode *********************************************************/

    . = ALIGN(4096);
    . += LOAD_ADDR;

    .pm_text : AT(ADDR(.pm_text)) {
        *(EXCLUDE_FILE (*_rm.obj *_rm.cc.obj) .text .text.*)
    }

    .pm_data ALIGN(4096) : AT(ADDR(.pm_data)) {
        *(EXCLUDE_FILE (*_rm.obj *_rm.cc.obj) .data .data.*)
    }

    .pm_rodata ALIGN(4096) : AT(ADDR(.pm_rodata)) {
        *(EXCLUDE_FILE (*_rm.obj *_rm.cc.obj) .rodata .rodata.*)
    }

    .pm_bss ALIGN(4096) (NOLOAD) : AT(ADDR(.pm_bss)) {
        __boot1_pm_bss_begin__ = .;
        *(EXCLUDE_FILE (*_rm.obj *_rm.cc.obj) .bss .bss.* COMMON)
        __boot1_pm_bss_end__ = .;
    }

    /* Real mode BSS **********************************************************/

    . = ALIGN(4096);
    . -= LOAD_ADDR;

    .bss : AT(ADDR(.bss) + LOAD_ADDR) ALIGN(4096) {
        . = ALIGN(4096);
        __boot1_rm_bss_begin__ = .;
        *_rm.obj(.bss .bss.* COMMON)
        *_rm.cc.obj(.bss .bss.* COMMON)
        __boot1_rm_bss_end__ = .;
    }
    . = ALIGN(4096);
}
