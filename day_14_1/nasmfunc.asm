[BITS 64]
[SECTION .text]
	GLOBAL	io_hlt, io_cli, io_sti, io_stihlt, io_out8, io_in8, load_idtr, get_cs, get_ds, get_ss
	GLOBAL	io_load_eflags, io_store_eflags
	GLOBAL	switch_context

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

switch_context:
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
	
	MOV  [RCX], RSP
	MOV  RSP, RDX
	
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
	RET

	GLOBAL  task_b_entry
	EXTERN  task_b_main

task_b_entry:
	MOV  RCX, RDI
	SUB  RSP, 0x20
	CALL task_b_main
	
	