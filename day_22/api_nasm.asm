[BITS 64]
[SECTION .text]

	GLOBAL  api_exit
api_exit:
	MOV  RDX, 4
	MOV  RAX, RCX
	INT  0x40

	GLOBAL  api_putchar
api_putchar:
	MOV  RDX, 1
	MOV  RAX, RCX
	INT  0x40
	RET
	
	GLOBAL  api_puts
api_puts:
	MOV  RDX, 2
	MOV  RAX, RCX
	INT  0x40
	RET
	
	GLOBAL  api_openwin
api_openwin:
	MOV  RAX, RDX
	MOV  RDX, 5
	INT  0x40
	RET
	
	GLOBAL  api_putstrwin
api_putstrwin:
	MOV  RAX, RDX
	MOV  R10, [RSP+40]
	MOV  RDX, 6
	INT  0x40
	RET
	
	GLOBAL  api_boxfilwin
api_boxfilwin:
	MOV  RAX, RDX
	MOV  R10, [RSP+40]
	MOV  R11, [RSP+48]
	MOV  RDX, 7
	INT  0x40
	RET
