NASM		= nasm
LD			= ld
FATIMG		= ..\fatimg\fatimg.exe
VBOX_MANAGE = "C:\Program Files\Oracle\VirtualBox\VBoxManage.exe"

VM_NAME     = helloos
STORAGECTL  = IDE

CC			= gcc
CFLAGS 		= -c -ffreestanding -fno-builtin -fno-stack-protector -mno-red-zone -fno-pie -fno-asynchronous-unwind-tables -O2 -mgeneral-regs-only
OBJCOPY     = objcopy
COPY		= copy

APP_CFLAGS	= -c -ffreestanding -fno-builtin -fno-stack-protector -mno-red-zone \
				-fno-pie -fno-asynchronous-unwind-tables -O2 -mgeneral-regs-only \
				-fno-zero-initialized-in-bss -mcmodel=large

all: efi.vdi

# Bootloader
helloos.obj: helloos.asm
	$(NASM) -f win64 -o helloos.obj helloos.asm

helloos.efi: helloos.obj
	$(LD) -m i386pep -pie --subsystem=10 --entry=_EfiMain -o helloos.efi helloos.obj

# 操作系统内核
bootpack.obj: bootpack.c bootpack.h
	$(CC) $(CFLAGS) -o bootpack.obj bootpack.c

kernel.obj: kernel.asm
	$(NASM) -f win64 -o kernel.obj kernel.asm -l kernel.lst
	
nasmfunc.obj: nasmfunc.asm
	$(NASM) -f win64 -o nasmfunc.obj nasmfunc.asm -l nasmfunc.lst

vsprintf.obj: ..\libc\vsprintf.c
	$(CC) -c ..\libc\vsprintf.c -o vsprintf.obj
	
hankaku.obj: hankaku.bin
	$(OBJCOPY) -I binary -O pe-x86-64 -B i386:x86-64 hankaku.bin hankaku.obj
	
int.obj: int.c
	$(CC) $(CFLAGS) -o int.obj int.c
	
fifo.obj: fifo.c
	$(CC) $(CFLAGS) -o fifo.obj fifo.c
	
memory.obj: memory.c
	$(CC) $(CFLAGS) -o memory.obj memory.c
	
sheet.obj: sheet.c
	$(CC) $(CFLAGS) -o sheet.obj sheet.c
	
timer.obj: timer.c
	$(CC) $(CFLAGS) -o timer.obj timer.c
	
task.obj: task.c
	$(CC) $(CFLAGS) -o task.obj task.c
	
memset.obj: ..\libc\memset.c
	$(CC) -c ..\libc\memset.c -o memset.obj
	
strcmp.obj: ..\libc\strcmp.c
	$(CC) -c ..\libc\strcmp.c -o strcmp.obj
	
console.obj: console.c
	$(CC) $(CFLAGS) -o console.obj console.c

fat.obj: fat.c
	$(CC) $(CFLAGS) -o fat.obj fat.c
	
pe.obj: pe.c
	$(CC) $(CFLAGS) -o pe.obj pe.c
	
paging.obj: paging.c
	$(CC) $(CFLAGS) -o paging.obj paging.c

bootpack.exe: bootpack.obj nasmfunc.obj hankaku.obj vsprintf.obj kernel.ld int.obj fifo.obj memory.obj sheet.obj timer.obj task.obj memset.obj console.obj strcmp.obj fat.obj pe.obj paging.obj
	$(LD) -m i386pep -T kernel.ld --image-base 0x200000 -o bootpack.exe bootpack.obj nasmfunc.obj hankaku.obj vsprintf.obj int.obj fifo.obj	memory.obj sheet.obj timer.obj task.obj memset.obj console.obj strcmp.obj fat.obj pe.obj paging.obj 

KERNEL.BIN: asmhead.asm bootpack.exe
	$(NASM) -f bin asmhead.asm -o asmhead.bin
	$(COPY) /B asmhead.bin+bootpack.exe kernel.bin

# 应用程序
	
petest.exe: petest.c app.ld
	$(CC) $(APP_CFLAGS) petest.c -o petest.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o petest.exe petest.obj

hello.exe: hello.asm app.ld
	$(NASM) -f win64 hello.asm -o hello.obj -l hello.lst
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o hello.exe hello.obj	

hello2.exe: hello2.asm app.ld
	$(NASM) -f win64 hello2.asm -o hello2.obj -l hello2.lst
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o hello2.exe hello2.obj
	
api_nasm.obj: api_nasm.asm
	$(NASM) -f win64 api_nasm.asm -o api_nasm.obj -l api_nasm.lst	

a.exe: a.c app.ld api_nasm.obj app.ld
	$(CC) $(APP_CFLAGS) a.c -o a.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o a.exe a.obj api_nasm.obj	

hello3.exe: hello3.c app.ld api_nasm.obj app.ld
	$(CC) $(APP_CFLAGS) hello3.c -o hello3.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o hello3.exe hello3.obj api_nasm.obj	

bug1.exe: bug1.c app.ld api_nasm.obj app.ld
	$(CC) $(APP_CFLAGS) bug1.c -o bug1.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o bug1.exe bug1.obj api_nasm.obj	

bug2.exe: bug2.c app.ld api_nasm.obj app.ld
	$(CC) $(APP_CFLAGS) bug2.c -o bug2.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o bug2.exe bug2.obj api_nasm.obj	

winhelo.exe: winhelo.c app.ld api_nasm.obj app.ld api_nasm.h
	$(CC) $(APP_CFLAGS) winhelo.c -o winhelo.obj
	$(LD) -m i386pep --image-base=0xffff800000000000 -T app.ld -o winhelo.exe winhelo.obj api_nasm.obj	


# 磁盘映像

efi/KERNEL.BIN: KERNEL.BIN
	@if not exist "efi" mkdir "efi"
	@copy /Y KERNEL.BIN efi\KERNEL.BIN

efi/EFI/BOOT/BOOTX64.EFI: helloos.efi
	@if not exist "efi\EFI\BOOT" mkdir "efi\EFI\BOOT"
	@copy /Y helloos.efi efi\EFI\BOOT\BOOTX64.EFI

efi.img: efi/EFI/BOOT/BOOTX64.EFI efi/KERNEL.BIN bootpack.c petest.exe hello.exe hello2.exe hello3.exe a.exe bug1.exe bug2.exe winhelo.exe
	@copy /Y bootpack.c efi\bootpack.c
	@copy /Y petest.exe efi\petest.exe
	@copy /Y hello.exe efi\hello.exe
	@copy /Y hello2.exe efi\hello2.exe
	@copy /Y hello3.exe efi\hello3.exe
	@copy /Y a.exe efi\a.exe
	@copy /Y bug1.exe efi\bug1.exe
	@copy /Y bug2.exe efi\bug2.exe
	@copy /Y winhelo.exe efi\winhelo.exe
	$(FATIMG) efi efi.img

efi.vdi: efi.img
	@-$(VBOX_MANAGE) storageattach $(VM_NAME) --storagectl $(STORAGECTL) --port 0 --device 0 --medium none
	@-$(VBOX_MANAGE) closemedium disk efi.vdi
	@-del /f /q efi.vdi 2>nul
	@$(VBOX_MANAGE) convertfromraw efi.img efi.vdi --format VDI
	@$(VBOX_MANAGE) storageattach $(VM_NAME) --storagectl $(STORAGECTL) --port 0 --device 0 --type hdd --medium efi.vdi

clean:
	@-del /f /q *.obj *.lst *.efi efi.img efi.vdi asmhead.bin kernel.bin *.exe 2>nul
	@-rmdir /s /q efi 2>nul

.PHONY: all clean