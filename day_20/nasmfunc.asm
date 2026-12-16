[BITS 64]
[SECTION .text]
	GLOBAL	io_hlt, io_cli, io_sti, io_stihlt, io_out8, io_in8, load_idtr, get_cs, get_ds, get_ss
	GLOBAL	io_load_eflags, io_store_eflags

io_hlt:
    HLT
    RET

io_cli:
    CLI
    RET

io_sti:
    STI
    RET

io_stihlt:
    STI
    HLT
    RET

io_out8:
    MOV		AL, DL
	MOV		DX, CX
    OUT		DX, AL
    RET
	
io_in8:
	MOV		DX, CX
	XOR		EAX, EAX
	IN		AL, DX
	RET

load_idtr:
    SUB RSP, 10
    MOV [RSP], CX
    MOV [RSP+2], RDX
    LIDT [RSP]
    ADD RSP, 10
    RET
	
get_cs:
    XOR EAX, EAX
    MOV AX, CS
    RET
	
get_ds:
	XOR	EAX, EAX
	MOV	AX, DS
	RET

get_ss:
	XOR	EAX, EAX
	MOV	AX, SS
	RET

io_load_eflags:
    PUSHFQ
    POP RAX
    RET

io_store_eflags:
    PUSH RCX
    POPFQ
    RET

    GLOBAL switch_context
switch_context:
    ; 保存当前上下文到 [RDX]
    mov [rdx + 0x40], rax
    mov [rdx + 0x48], rbx

    ; RCX/RDX 是易失寄存器，且入口已被参数占用。
    ; 这里保存参数值；调用者不要求 RCX/RDX 跨调用保持。
    mov [rdx + 0x50], rcx        ; next_ctx 参数值
    mov [rdx + 0x58], rdx        ; current_ctx 参数值

    ; Windows x64 中 RDI/RSI 是非易失寄存器，必须保存原始值
    mov [rdx + 0x60], rdi
    mov [rdx + 0x68], rsi

    lea rax, [rsp + 8]
    mov [rdx + 0x70], rax        ; 保存 RSP，等价于 ret 后的 RSP
    mov [rdx + 0x78], rbp

    mov [rdx + 0x80], r8
    mov [rdx + 0x88], r9
    mov [rdx + 0x90], r10
    mov [rdx + 0x98], r11
    mov [rdx + 0xa0], r12
    mov [rdx + 0xa8], r13
    mov [rdx + 0xb0], r14
    mov [rdx + 0xb8], r15

    mov rax, cr3
    mov [rdx + 0x00], rax        ; CR3

    mov rax, [rsp]
    mov [rdx + 0x08], rax        ; RIP = 返回地址

    pushfq
    pop qword [rdx + 0x10]       ; RFLAGS

    xor eax, eax
    mov ax, cs
    mov [rdx + 0x20], rax        ; CS

    xor eax, eax
    mov ax, ss
    mov [rdx + 0x28], rax        ; SS

    xor eax, eax
    mov ax, fs
    mov [rdx + 0x30], rax        ; FS

    xor eax, eax
    mov ax, gs
    mov [rdx + 0x38], rax        ; GS

    ;fxsave [rdx + 0xc0]

    ; 从 [RCX] 恢复 next 上下文
    ; 临时用 RDI 保存 next_ctx 基址。
    ; 当前 RDI 已保存到 current_ctx，最后会从 next_ctx 恢复 RDI。
    mov rdi, rcx

    ; 为 iretq 构建栈帧，顺序必须为：
    ; SS, RSP, RFLAGS, CS, RIP
    push qword [rdi + 0x28]      ; SS
    push qword [rdi + 0x70]      ; RSP
	or   qword[rdi + 0x10], 0x200
    push qword [rdi + 0x10]      ; RFLAGS
    push qword [rdi + 0x20]      ; CS
    push qword [rdi + 0x08]      ; RIP

    ;fxrstor [rdi + 0xc0]

    mov rax, [rdi + 0x00]
    mov cr3, rax                 ; CR3

    mov rax, [rdi + 0x30]
    mov fs, ax

    mov rax, [rdi + 0x38]
    mov gs, ax

    ; 恢复通用寄存器。
    ; 注意：RDI 作为基址要最后恢复。
    mov rbx, [rdi + 0x48]
    mov rbp, [rdi + 0x78]

    mov r8,  [rdi + 0x80]
    mov r9,  [rdi + 0x88]
    mov r10, [rdi + 0x90]
    mov r11, [rdi + 0x98]
    mov r12, [rdi + 0xa0]
    mov r13, [rdi + 0xa8]
    mov r14, [rdi + 0xb0]
    mov r15, [rdi + 0xb8]

    mov rsi, [rdi + 0x68]        ; Windows x64：恢复非易失 RSI
    mov rcx, [rdi + 0x50]
    mov rdx, [rdi + 0x58]
    mov rax, [rdi + 0x40]

    ; 最后恢复 RDI 基址本身
    mov rdi, [rdi + 0x60]

    iretq

	
	GLOBAL	get_cr3
get_cr3:
	MOV  RAX, CR3
	RET
	
	GLOBAL set_cr3, load_gdt, reload_cs

set_cr3:
    MOV RAX, RCX
    MOV CR3, RAX
    RET

load_gdt:
    LGDT [RCX]
    RET

reload_cs:
    PUSH RCX
    LEA  RAX, [REL .next]
    PUSH RAX
    RETFQ
.next:
	MOV  AX, 2 * 8
    MOV  DS, AX
    MOV  ES, AX
    MOV  SS, AX
	MOV  FS, AX
	MOV  GS, AX
    RET
	
	GLOBAL asm_invlpg
asm_invlpg:
	INVLPG [RCX]
	RET
	
	GLOBAL inthandler40
	EXTERN inthandler40_sub
inthandler40:
	STI
	; 保存寄存器值的PUSH
	PUSH RAX
	PUSH RBX
	PUSH RCX
	PUSH RDX
	PUSH RSI
	PUSH RDI
	PUSH RBP
	PUSH R8
	PUSH R9
	PUSH R10
	PUSH R11
	PUSH R12
	PUSH R13
	PUSH R14
	PUSH R15
	; 向inthandler40_sub传递参数的PUSH
	PUSH RAX
	PUSH RBX
	PUSH RSI
	PUSH RDI
	PUSH RBP
	PUSH R10
	PUSH R11
	PUSH R12
	PUSH R13
	PUSH R14
	PUSH R15
	SUB  RSP, 32

	CALL inthandler40_sub
	
	ADD  RSP, 8*11+32
	
	POP  R15
	POP  R14
	POP  R13
	POP  R12
	POP  R11
	POP  R10
	POP  R9
	POP  R8
	POP  RBP
	POP  RDI
	POP  RSI
	POP  RDX
	POP  RCX
	POP  RBX
	POP  RAX
	IRETQ