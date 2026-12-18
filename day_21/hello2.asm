[BITS 64]
	GLOBAL	app_main
[SECTION .text]
app_main:
	MOV  RDX, 2
	MOV  RAX, msg
	INT  0x40
	MOV  RDX, 4
	INT  0x40
[SECTION .data]
msg:
	DB   "hello, world", 0