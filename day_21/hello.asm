[BITS 64]
	GLOBAL	app_main
[SECTION .text]
app_main:
	MOV  RDX, 1
	MOV  AL, 'h'
	INT  0x40
	MOV  AL, 'e'
	INT  0x40
	MOV  AL, 'l'
	INT  0x40
	MOV  AL, 'l'
	INT  0x40
	MOV  AL, 'o'
	INT  0x40

	MOV  RAX, 0
	MOV  RDX, 4
	INT  0x40