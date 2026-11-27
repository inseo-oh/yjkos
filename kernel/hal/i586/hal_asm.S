	/*
	*       Copyright (c) 2026, Oh Inseo
	*       SPDX-License-Identifier: BSD-2-Clause
	*       See LICENSE for details.
	*/



	.global hal_i586_context_switch
	.type   hal_i586_context_switch, @function
hal_i586_context_switch:
	/*
	*       Registers to preserve: ebx, esi, edi, ebp, esp, eflags
	*       Register that doesn't need to be preserved: eax, ecx, edx
	*/
	push    %ebp
	mov     %esp, %ebp
	/*
	*       Current stack layout:
	*       | EBP + 16 | Argument #3 of hal_i586_context_switch(): uint32_t restore_with_iret (boolean)
	*       | EBP + 12 | Argument #2 of hal_i586_context_switch(): void *new_stack_ptr
	*       | EBP + 8  | Argument #1 of hal_i586_context_switch(): void **old_stack_ptr
	*       | EBP + 4  | Return address for hal_i586_context_switch() call
	*       | EBP      | Saved EBP
	*/
	pushf   /* Save EFLAGS */
	mov     %cs, %ecx
	sub     $8, %esp    /* Skip IRET_CS, IRET_SS */
	mov     (%ebp), %ecx
	push    %ecx        /* Save EBP */

	push    %ebx        /* Save EBX */
	push    %esi        /* Save ESI */
	push    %edi        /* Save EDI */
	/*
	*       Current stack layout:
	*       | EBP + 8  | Arguments above
	*       | EBP + 4  | Return address for hal_i586_context_switch() call
	*       | EBP      | Saved EBP (IRET_ESP in the context layout, but unused during save)
	*       | EBP - 4  | Saved EFLAGS
	*       | EBP - 8  | IRET_CS (Ignored)
	*       | EBP - 12 | IRET_SS (Ignored)
	*       | EBP - 16 | Saved EBP (This is what actually gets used)
	*       | EBP - 20 | Saved EBX
	*       | EBP - 24 | Saved ESI
	*       | EBP - 28 | Saved EDI
	*/

	/*      Save old stack and load new stack */
	mov     8(%ebp), %ecx
	mov     %esp, (%ecx)
	mov     12(%ebp), %esp

	/*
	*       Current stack layout:
	*       | ESP + 40 | MAIN_ARG0
	*       | ESP + 36 | MAIN_RET_ADDR                    <--- Beginning of new call frame
	*       | ESP + 32 | Saved EIP (Where RET will be executed)
	*       | ESP + 28 | IRET_ESP (Ignored on RET path)
	*       | ESP + 24 | Saved EFLAGS
	*       | ESP + 20 | IRET_CS (Ignored on RET path)
	*       | ESP + 16 | IRET_SS (Ignored on RET path)
	*       | ESP + 12 | Saved EBP
	*       | ESP + 8  | Saved EBX
	*       | ESP + 4  | Saved ESI
	*       | ESP + 0  | Saved EDI
	*/
	pop     %edi /* Restore EDI */
	pop     %esi /* Restore ESI */
	pop     %ebx /* Restore EBX */
1:
	cmpw    $1, 16(%ebp) /* restore_with_iret ? */
	je      1f
	jmp     2f
1:
	/*      IRET path */
	pop     %ebp /* Restore EBP */
	/*
	*       At this point we are roughly here:
	*       | ESP + 16 | Saved EIP
	*       | ESP + 12 | IRET_ESP
	*       | ESP + 8  | Saved EFLAGS
	*       | ESP + 4  | IRET_CS
	*       | ESP + 0  | IRET_SS
	*
	*       But IRET needs to see in this order: EIP, CS, EFLAGS, ESP, SS
	*       So we have to swap EIP and CS in stack.
	*/
	mov     16(%esp), %ecx  /* ECX = <Saved EIP> */
	mov     0(%esp), %edx   /* EDX = <IRET_SS> */
	mov     %edx, 16(%esp)  /* <Saved EIP> = EDX */
	mov     %ecx, 0(%esp)   /* <IRET_SS> = ECX */

	/*      Load data segment selectors */
	mov     hal_i586_gdt_user_ds, %ecx
	mov     %cx, %ds
	mov     %cx, %es
	mov     %cx, %fs
	mov     %cx, %gs

	/*
	*       Current stack layout:
	*       | ESP + 24 | MAIN_ARG0
	*       | ESP + 20 | MAIN_RET_ADDR  <--- Beginning of new call frame
	*       | ESP + 16 | IRET_SS
	*       | ESP + 12 | IRET_ESP
	*       | ESP + 8  | Saved EFLAGS
	*       | ESP + 4  | IRET_CS
	*       | ESP + 0  | Saved EIP
	*/
	iret
2:
	/*      RET path */
	pop     %ebp      /* Restore EBP */
	add     $8, %esp /* Skip IRET_SS, IRET_CS */
	popf    /* Restore EFLAGS */
	add     $4, %esp /* Skip IRET_ESP */
	/*
	*       Current stack layout:
	*       | ESP + 8 | MAIN_ARG0
	*       | ESP + 4 | MAIN_RET_ADDR  <--- Beginning of new call frame
	*       | ESP + 0 | Saved EIP (Where RET will be executed)
	*/
	ret
	.size   hal_i586_context_switch, .-hal_i586_context_switch

