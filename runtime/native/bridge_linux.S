# Linux: between the runtime (the host's stack) and the decompiled C (the game's stack). Both use System V's calling
# convention, so only the stack, the float mode and r15 change; bridge.asm is the same for Windows. The offsets are
# NativeFrame's and Callout's (game_block.cpp). docs/plan.md, "How it works".
    .set frame_host_rsp, 0
    .set frame_ints, 8
    .set frame_floats, 56
    .set frame_function, 88
    .set frame_guest_sp, 92
    .set frame_result, 96
    .set frame_result_float, 104
    .set frame_host_csr, 108
    .set frame_callout, 112
    .set block_call, 0x04000010     # game/build.py puts the call there.
    .set entry_bytes, 56            # native_enter's six registers and eight bytes that align the stack.
    .set callout_bytes, 0x70        # A Callout (0x6C bytes), aligned.

    .section .rodata
    .balign 4
game_csr: .long 0xFFC0              # Toward zero, denormals as zero, no exceptions: the PS2's float unit.

    .text
# void native_enter(NativeFrame* frame): calls the C function.
    .globl native_enter
    .type native_enter, @function
native_enter:
    .cfi_startproc
    push %rbp
    .cfi_adjust_cfa_offset 8
    .cfi_offset %rbp, -16
    push %rbx
    .cfi_adjust_cfa_offset 8
    .cfi_offset %rbx, -24
    push %r12
    .cfi_adjust_cfa_offset 8
    .cfi_offset %r12, -32
    push %r13
    .cfi_adjust_cfa_offset 8
    .cfi_offset %r13, -40
    push %r14
    .cfi_adjust_cfa_offset 8
    .cfi_offset %r14, -48
    push %r15
    .cfi_adjust_cfa_offset 8
    .cfi_offset %r15, -56
    sub $8, %rsp
    .cfi_adjust_cfa_offset 8
    .cfi_remember_state
    mov %rdi, %r15
    mov %rsp, frame_host_rsp(%r15)
    stmxcsr frame_host_csr(%r15)
    ldmxcsr game_csr(%rip)
    mov frame_ints+8(%r15), %rsi
    mov frame_ints+16(%r15), %rdx
    mov frame_ints+24(%r15), %rcx
    mov frame_ints+32(%r15), %r8
    mov frame_ints+40(%r15), %r9
    .irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movss frame_floats+4*\n(%r15), %xmm\n
    .endr
    # No address of the PC may stay behind in a register: the C saves some on the game's stack, unset variables take
    # them from there, and two games that play online would no longer be the same.
    xor %ebx, %ebx
    xor %ebp, %ebp
    xor %r10d, %r10d
    xor %r12d, %r12d
    xor %r13d, %r13d
    xor %r14d, %r14d
    .irp n, 8, 9, 10, 11, 12, 13, 14, 15
    xorps %xmm\n, %xmm\n
    .endr
    mov frame_function(%r15), %r11d
    mov frame_ints(%r15), %rdi
    # From here the frame is found through r15, which the C leaves alone.
    .cfi_escape 0x0f, 6, 0x7f, 0, 0x06, 0x23, entry_bytes+8, 0x96   # CFA = *(r15 + 0) + entry_bytes + 8
    mov frame_guest_sp(%r15), %esp
    mov $block_call, %eax
    jmp *%rax                       # It calls r11 and comes back below.
    .globl native_return
native_return:
    mov %rax, frame_result(%r15)
    movss %xmm0, frame_result_float(%r15)
    ldmxcsr frame_host_csr(%r15)
    mov frame_host_rsp(%r15), %rsp
    .cfi_restore_state
    add $8, %rsp
    .cfi_adjust_cfa_offset -8
    .irp reg, r15, r14, r13, r12, rbx, rbp
    pop %\reg
    .cfi_adjust_cfa_offset -8
    .cfi_restore %\reg
    .endr
    ret
    .cfi_endproc
    .size native_enter, .-native_enter

# The C calls a PS2 address (in r11d): jumped to by the block's stubs. It runs on the host's stack below native_enter's
# frame, and its unwind data describe that frame, so an exception of the runtime passes over the C.
    .globl native_callout
    .type native_callout, @function
native_callout:
    .cfi_startproc
    .cfi_def_cfa %rsp, callout_bytes+entry_bytes+8
    .cfi_offset %rbp, -16
    .cfi_offset %rbx, -24
    .cfi_offset %r12, -32
    .cfi_offset %r13, -40
    .cfi_offset %r14, -48
    .cfi_offset %r15, -56
    mov %esp, %r10d
    mov frame_host_rsp(%r15), %rsp
    sub $callout_bytes, %rsp
    mov %rdi, (%rsp)
    mov %rsi, 8(%rsp)
    mov %rdx, 16(%rsp)
    mov %rcx, 24(%rsp)
    mov %r8, 32(%rsp)
    mov %r9, 40(%rsp)
    .irp n, 0, 1, 2, 3, 4, 5, 6, 7
    movss %xmm\n, 48+4*\n(%rsp)
    .endr
    mov %r10, 80(%rsp)
    mov %r11, 88(%rsp)
    ldmxcsr frame_host_csr(%r15)
    mov %r15, %rdi
    mov %rsp, %rsi
    call *frame_callout(%r15)
    ldmxcsr game_csr(%rip)
    mov 96(%rsp), %rax
    movss 104(%rsp), %xmm0
    mov 80(%rsp), %rsp
    .irp reg, ecx, edx, esi, edi, r8d, r9d, r10d, r11d      # As at the entry.
    xor %\reg, %\reg
    .endr
    .irp n, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    xorps %xmm\n, %xmm\n
    .endr
    ret
    .cfi_endproc
    .size native_callout, .-native_callout

# void switch_stack(void** from, void* to): goes on where `to` was left and leaves its own place in `from`
# (ee/retained_ee_stack.cpp). A stack keeps the registers a call keeps, and its float modes.
    .globl switch_stack
    .type switch_stack, @function
switch_stack:
    .cfi_startproc
    push %rbp
    push %rbx
    push %r12
    push %r13
    push %r14
    push %r15
    sub $8, %rsp
    stmxcsr (%rsp)
    fnstcw 4(%rsp)
    mov %rsp, (%rdi)
    mov %rsi, %rsp
    ldmxcsr (%rsp)
    fldcw 4(%rsp)
    add $8, %rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbx
    pop %rbp
    ret
    .cfi_endproc
    .size switch_stack, .-switch_stack

# Where a new stack begins: r12 holds the function, r13 its argument. Nothing lies above it.
    .globl first_on_stack
    .type first_on_stack, @function
first_on_stack:
    .cfi_startproc
    .cfi_undefined %rip
    mov %r13, %rdi
    call *%r12
    ud2
    .cfi_endproc
    .size first_on_stack, .-first_on_stack
    .section .note.GNU-stack, "", @progbits
