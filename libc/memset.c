#include <stddef.h>
#include <stdint.h>

void *memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char *)s;
    uint64_t v = (unsigned char)c;
    v *= 0x0101010101010101ULL;
    while (n >= 8) {
        *(uint64_t *)p = v;
        p += 8;
        n -= 8;
    }
    while (n > 0) {
        *p++ = (unsigned char)c;
        n--;
    }
    return s;
}