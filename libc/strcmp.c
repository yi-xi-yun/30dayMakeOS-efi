#include <ctype.h>

size_t strlen(const char *s) {
    const char *p = s;
    while (*p) {
        p++;
    }
    return (size_t)(p - s);
}

int strcmp(const char *s1, const char *s2) {
    const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    while (*p1 && *p1 == *p2) {
        p1++; p2++;
    }
    return *p1 - *p2;
}

int strncmp(const char *s1, const char *s2, size_t n){
	const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    while (n && *p1 && (*p1 == *p2)) {
        ++p1; ++p2; --n;
    }
    if (n == 0)
        return 0;
    return *p1 - *p2;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while (*d++ = *src++);
    return dest;
}

void *memcpy(void *dest, const void *src, size_t n) {
    char *d = dest;
    const char *s = src;
    while (n--) *d++ = *s++;
    return dest;
}
