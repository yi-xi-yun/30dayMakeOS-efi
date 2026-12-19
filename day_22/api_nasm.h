#include <stdint.h>

void api_putchar(int c);
void api_puts(char *s);
void api_exit(int status);
uint64_t api_openwin(unsigned *buf, char *title, int xsiz, int ysiz);
void api_putstrwin(uint64_t win, int col, int x, int y, char *str);
void api_boxfilwin(uint64_t win, int col, int x0, int y0, int x1, int y1);
