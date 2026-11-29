.section .text
.code16
.global _start

_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7dff, %sp
    sti
10:
    movb $0x00, %bh
    call clear_scr
    movb $0x11, %bh
    call clear_scr
    movb $0x22, %bh
    call clear_scr
    movb $0x33, %bh
    call clear_scr
    movb $0x44, %bh
    call clear_scr
    movb $0x55, %bh
    call clear_scr
    movb $0x66, %bh
    call clear_scr
    movb $0x77, %bh
    call clear_scr
    jmp 10b

/*
 * clear_scr: Clears screen with a color
 * Registers:
 * - BH: Color to clear to
 */
clear_scr:
    movw $0x0600, %ax
    xorw %cx, %cx
    movw $0x184f, %dx
    int $0x10
    ret

halt:
    cli
hang:
    hlt
    jmp hang
