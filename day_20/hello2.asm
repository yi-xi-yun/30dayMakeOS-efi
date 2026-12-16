[BITS 64]
	GLOBAL	app_main
[SECTION .text]
app_main:
	MOV  RDX, 2
	MOV  RAX, msg
	INT  0x40
	MOV  RAX, 0
	RET
[SECTION .data]
msg:
	DB   "hello, world", 0