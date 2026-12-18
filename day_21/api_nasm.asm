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