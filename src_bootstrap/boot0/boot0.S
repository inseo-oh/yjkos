/*
 * Copyright (c) 2026, Oh Inseo
 * SPDX-License-Identifier: BSD-2-Clause
 * See LICENSE for details.
 */
.section .text
.code16
.global _start

_start:
    jmp boot
    nop

_bpb_oemid:                        .ascii "YJK/OS  "
_bpb_bytes_per_sector:             .word 0
_bpb_sectors_per_cluster:          .byte 0
_bpb_num_of_reserved_sectors:      .word 0
_bpb_num_of_fats:                  .byte 0
_bpb_num_of_root_dir_entries:      .word 0
_bpb_total_sectors_of_logical_vol: .word 0
_bpb_media_descriptor_type:        .byte 0
_bpb_num_of_sectors_per_fat:       .word 0
_bpb_num_of_sectors_per_track:     .word 0
_bpb_num_of_heads:                 .word 0
_bpb_num_of_hidden_sectors:        .long 0
_bpb_num_of_large_sectors:         .long 0
_ebpb:                             .space 26

_boot_drive:   .byte 0
_root_dir_lba: .word 0
_data_lba:     .word 0
boot1_filename: .ascii "BOOT1   SYS"

boot:
    /* BIOS may enter at 0000:7c00 or 07c0:0000; normalize CS:IP. */
    ljmp $0x0000, $10f

10:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7c00, %sp
    movb %dl, _boot_drive
    sti

    movb $0x00, %bh
    call clear_scr

    /* Read FAT ***************************************************************/
    movw _bpb_num_of_reserved_sectors, %si
    movw _bpb_num_of_sectors_per_fat, %di
    movw $0x9000, %bx
10:
    movw %si, %ax
    call _read_sector
    jc disk_error
    incw %si
    addw $512, %bx
    dec %di
    jz 10f
    jmp 10b
10:
    /* Read root directory ****************************************************/
    /* On FAT12, root directory is placed right after the FAT */
    movzbw _bpb_num_of_fats, %ax            /* LBA = _bpb_num_of_fats */
    mulw _bpb_num_of_sectors_per_fat        /* LBA *= _bpb_num_of_sectors_per_fat */
    addw _bpb_num_of_reserved_sectors, %ax  /* LBA += _bpb_num_of_reserved_sectors */
    movw %ax, _root_dir_lba

    /* Read root directory to memory at 0x8000 */
    movw $0x8000, %bx
    call _read_sector
    jc disk_error
    
    /* Search for boot file ***************************************************/
    cld
    movw $0x8000, %bx
10:
    /* Check end of directory */
    movw $boot1_filename, %si
    movw %bx, %di
    movw $11, %cx 
    repe cmpsb  /* memcmp((void *)0x8000, $boot1_filename, 11) */
    je 20f      /* Found */

    /* Move to next */
    addw $32, %bx
    cmpw $0x8200, %bx
    jb 10b  /* Go to next */
    jmp 10f /* Not found */
10:
    /* Not found */
    movb $0x11, %bh
    call clear_scr
    jmp halt
20:
    /* Found boot file ********************************************************/
    movw 0x1a(%bx), %cx   /* CX = <First cluster> */
    movl 0x1c(%bx), %edx  /* EDX = <File size> */

    /* Find start LBA of data area ********************************************/
    /* root_dir_sectors = (root_entry_count * 32 + bytes_per_sector - 1) / bytes_per_sector */
    mov _bpb_num_of_root_dir_entries, %ax
    shlw $5, %ax /* ax <<= 5 */
    addw _bpb_bytes_per_sector, %ax
    decw %ax
    xorw %dx, %dx
    divw _bpb_bytes_per_sector

    /* _data_lba = _root_dir_lba + root_dir_sectors */
    addw _root_dir_lba, %ax
    movw %ax, _data_lba

    movw $0x0000, %bx /* Destination offset */
    movw $0x1000, %dx
    mov %dx, %es /* Set ES to 0x1000 */
10:
    /* cluster_lba = data_lba + (cluster - 2) * sectors_per_cluster */
    push %cx
    mov %cx, %ax
    subw $2, %ax /* cluster -= 2 (Valid FAT cluster number starts with 2) */
    movzbw _bpb_sectors_per_cluster, %cx
    mulw %cx
    addw _data_lba, %ax
    pop %cx

    /* AX now contains LBA address of the cluster */

    /* Read data to memory at 0x1000:BX */
    pushw %cx
    call _read_sector
    popw %cx
    jc disk_error

    push %bx /* Save BX (containing current address) */
    /* Calculate next cluster *************************************************/
    /* fat_offset = cluster + (cluster / 2) */
    movw %cx, %ax
    shrw $1, %ax
    addw %cx, %ax
    /* Read 16-bit table entry */
    movw %ax, %bx
    movw 0x9000(%bx), %ax
    /* Parse table value */
    testw $1, %cx
    jnz 20f
    andw $0xfff, %ax
    jmp 30f
20:
    shrw $4, %ax
30:
    popw %bx        /* Restore BX (containing current address) */

    cmpw $0xff8, %ax /* End of cluster chain? */
    jae 40f

    addw $512, %bx /* Move to next sector */
    jc file_too_large  /* boot1 is Too large */

    movw %ax, %cx /* Update current cluster */
    jmp 10b
40:
    movb $0x77, %bh
    call clear_scr

    ljmp $0x1000, $0x0000

    jmp halt

/*
 * Converts LBA to CHS
 * Inputs:
 *  - AX: LBA
 * Outputs:
 *  - CH: Cylinder (lower 8 bits)
 *  - CL: Sector + Cylinder (upper 2 bits)
 *  - DH: Head
 *
 * Clobbers: AX, CX, DX
 */
lba_to_chs:
    /* Calculate sector number, and <LBA / SPT> */
    xorw %dx, %dx
    divw _bpb_num_of_sectors_per_track /* AX = <TEMP>, DX = <LBA> % <SPT>  */
    movb %dl, %cl                      /* CL = <Sector(0-based)> */
    incb %cl                           /* Sectors always start from 1*/
    /* Calculate head and cylinder */
    xorw %dx, %dx
    divw _bpb_num_of_heads             /* AX = <Cylinder>, DX = <Head> */
    movb %dl, %dh                      /* DH = <Head> */
    movb %al, %ch                      /* CH = <Cylinder> */
    /* Encode upper 2-bit of cylinder */
    andb $0x03, %ah                    /* <Upper 8-bit of cylinder> &= 0x03 (We will call it CYLH) */
    shlb $6, %ah                       /* <CYLH> <<= 6 */
    orb %ah, %cl                       /* CL |= <CYLH> */
    ret

/*
 * Reads a sector from disk
 * Inputs:
 *  - AX:    LBA
 *  - ES:BX: Destionation
 * Outputs:
 *  - CF = Error
 *
 * Clobbers: AX, CX, DX
 */
_read_sector:
    call lba_to_chs
    movb _boot_drive, %dl
    movw $0x0201, %ax
    int $0x13
    ret

/*
 * Clears screen with a color
 * Inputs:
 *  - BH: Color to clear to
 */
clear_scr:
    movw $0x0600, %ax
    xorw %cx, %cx
    movw $0x184f, %dx
    int $0x10
    ret
disk_error:
    movb $0x22, %bh
    call clear_scr
file_too_large:
    movb $0x33, %bh
    call clear_scr
halt:
    cli
    hlt
    jmp halt

.org 510
.word 0xaa55
