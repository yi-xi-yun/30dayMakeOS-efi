#include "api_nasm.h"

unsigned buf[150 * 50];

void app_main(){
	uint64_t win = api_openwin(buf, "hello", 150, 50);
	api_boxfilwin(win, 0x80ffff, 8, 36, 141, 43);
	api_putstrwin(win, 0x000000, 28, 28, "hello, world");
	api_exit(0);
}