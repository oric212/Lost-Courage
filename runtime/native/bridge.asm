; Between the runtime (Windows' calling convention, the host's stack) and the decompiled C (System V's, the game's stack).
; docs/plan.md, "How it works". r15 holds the NativeFrame while C runs; the C is compiled to leave it alone.

frame_host_rsp      equ 0
frame_ints          equ 8
frame_floats        equ 56
frame_function      equ 88
frame_guest_sp      equ 92
frame_result        equ 96
frame_result_float  equ 104
frame_host_csr      equ 108
frame_callout       equ 112
block_call          equ 04000010h   ; game/build.py puts the call there.

PUBLIC native_return

.const
align 4
game_csr dd 0FFC0h      ; Toward zero, denormals as zero, no exceptions: the PS2's float unit.

.code

; void native_enter(NativeFrame* frame): calls the C function.
native_enter PROC FRAME
    push rbp
    .pushreg rbp
    push rbx
    .pushreg rbx
    push rdi
    .pushreg rdi
    push rsi
    .pushreg rsi
    push r12
    .pushreg r12
    push r13
    .pushreg r13
    push r14
    .pushreg r14
    push r15
    .pushreg r15
    sub rsp, 0A8h
    .allocstack 0A8h
offset_ = 0
    IRP reg, <xmm6, xmm7, xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15>
    movaps [rsp + offset_], reg
    .savexmm128 reg, offset_
offset_ = offset_ + 16
    ENDM
    .endprolog
    mov r15, rcx
    mov [r15 + frame_host_rsp], rsp
    stmxcsr dword ptr [r15 + frame_host_csr]
    ldmxcsr game_csr
    mov rdi, [r15 + frame_ints]
    mov rsi, [r15 + frame_ints + 8]
    mov rdx, [r15 + frame_ints + 16]
    mov rcx, [r15 + frame_ints + 24]
    mov r8, [r15 + frame_ints + 32]
    mov r9, [r15 + frame_ints + 40]
offset_ = 0
    IRP reg, <xmm0, xmm1, xmm2, xmm3, xmm4, xmm5, xmm6, xmm7>
    movss reg, dword ptr [r15 + frame_floats + offset_]
offset_ = offset_ + 4
    ENDM
    ; No address of the PC may stay behind in a register: the C saves some on the game's stack, unset variables take
    ; them from there, and two games that play online would no longer be the same.
    xor ebx, ebx
    xor ebp, ebp
    xor r10d, r10d
    xor r12d, r12d
    xorps xmm8, xmm8
    xorps xmm9, xmm9
    xorps xmm10, xmm10
    mov r11d, [r15 + frame_function]
    mov esp, [r15 + frame_guest_sp]
    mov eax, block_call
    jmp rax                 ; It calls r11 and comes back below.
native_return::
    mov [r15 + frame_result], rax
    movss dword ptr [r15 + frame_result_float], xmm0
    ldmxcsr dword ptr [r15 + frame_host_csr]
    mov rsp, [r15 + frame_host_rsp]
offset_ = 0
    IRP reg, <xmm6, xmm7, xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15>
    movaps reg, [rsp + offset_]
offset_ = offset_ + 16
    ENDM
    add rsp, 0A8h
    pop r15
    pop r14
    pop r13
    pop r12
    pop rsi
    pop rdi
    pop rbx
    pop rbp
    ret
native_enter ENDP

; The C calls a PS2 address (in r11d): jumped to by the block's stubs. It runs on the host's stack below native_enter's
; frame. Its unwind data describe native_enter's frame plus its own 100h bytes, so an exception passes over the C.
native_callout PROC FRAME
    .pushreg rbp
    .pushreg rbx
    .pushreg rdi
    .pushreg rsi
    .pushreg r12
    .pushreg r13
    .pushreg r14
    .pushreg r15
    .allocstack 1A8h
offset_ = 100h
    IRP reg, <xmm6, xmm7, xmm8, xmm9, xmm10, xmm11, xmm12, xmm13, xmm14, xmm15>
    .savexmm128 reg, offset_
offset_ = offset_ + 16
    ENDM
    .endprolog
    mov r10d, esp
    mov rsp, [r15 + frame_host_rsp]
    sub rsp, 100h
    mov [rsp + 20h], rdi
    mov [rsp + 28h], rsi
    mov [rsp + 30h], rdx
    mov [rsp + 38h], rcx
    mov [rsp + 40h], r8
    mov [rsp + 48h], r9
offset_ = 50h
    IRP reg, <xmm0, xmm1, xmm2, xmm3, xmm4, xmm5, xmm6, xmm7>
    movss dword ptr [rsp + offset_], reg
offset_ = offset_ + 4
    ENDM
    mov [rsp + 70h], r10
    mov [rsp + 78h], r11
    ldmxcsr dword ptr [r15 + frame_host_csr]
    mov rcx, r15
    lea rdx, [rsp + 20h]
    call qword ptr [r15 + frame_callout]
    ldmxcsr game_csr
    mov rax, [rsp + 80h]
    movss xmm0, dword ptr [rsp + 88h]
    mov rsp, [rsp + 70h]
    xor ecx, ecx            ; As at the entry.
    xor edx, edx
    xor r8d, r8d
    xor r9d, r9d
    xor r10d, r10d
    xor r11d, r11d
    xorps xmm1, xmm1
    xorps xmm2, xmm2
    xorps xmm3, xmm3
    xorps xmm4, xmm4
    xorps xmm5, xmm5
    ret
native_callout ENDP
END
