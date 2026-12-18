#include "bootpack.h"

static struct MEMMAN g_memman;

extern BOOT_INFO *g_bootinfo;

void memman_init(struct MEMMAN *man) {
    man->frees = 0;
    man->maxfrees = 0;
    man->lostsize = 0;
    man->losts = 0;
}

uint64_t memman_total(struct MEMMAN *man) {
    uint64_t t = 0;
    for (int i = 0; i < man->frees; i++)
        t += man->free[i].size;
    return t;
}

uint64_t memman_alloc(struct MEMMAN *man, uint64_t size) {
    size = MEM_ALIGN_UP(size);
    if (size == 0)
        return 0;

    for (int i = 0; i < man->frees; i++) {
        if (man->free[i].size >= size) {
            uint64_t a = man->free[i].addr;
            man->free[i].addr += size;
            man->free[i].size -= size;
            if (man->free[i].size == 0) {
                man->frees--;
                for (; i < man->frees; i++)
                    man->free[i] = man->free[i + 1];
            }
            return a;
        }
    }
    return 0;
}

int memman_free(struct MEMMAN *man, uint64_t addr, uint64_t size) {
    int i, j;

    for (i = 0; i < man->frees; i++) {
        if (man->free[i].addr > addr)
            break;
    }

    if (i > 0) {
        if (man->free[i - 1].addr + man->free[i - 1].size == addr) {
            man->free[i - 1].size += size;
            if (i < man->frees) {
                if (addr + size == man->free[i].addr) {
                    man->free[i - 1].size += man->free[i].size;
                    man->frees--;
                    for (; i < man->frees; i++)
                        man->free[i] = man->free[i + 1];
                }
            }
            return 0;
        }
    }

    if (i < man->frees) {
        if (addr + size == man->free[i].addr) {
            man->free[i].addr = addr;
            man->free[i].size += size;
            return 0;
        }
    }

    if (man->frees < MEMMAN_FREES) {
        for (j = man->frees; j > i; j--)
            man->free[j] = man->free[j - 1];
        man->frees++;
        if (man->maxfrees < man->frees)
            man->maxfrees = man->frees;
        man->free[i].addr = addr;
        man->free[i].size = size;
        return 0;
    }

    man->losts++;
    man->lostsize += size;
    return -1;
}

static int subtract_one(uint64_t start, uint64_t end,
                        uint64_t r_start, uint64_t r_end,
                        uint64_t out[2][2]) {
    if (end <= r_start || r_end <= start) {
        out[0][0] = start;
        out[0][1] = end;
        return 1;
    }
    if (start >= r_start && end <= r_end)
        return 0;
    if (start >= r_start) {
        out[0][0] = r_end;
        out[0][1] = end;
        return 1;
    }
    if (end <= r_end) {
        out[0][0] = start;
        out[0][1] = r_start;
        return 1;
    }
    out[0][0] = start;
    out[0][1] = r_start;
    out[1][0] = r_end;
    out[1][1] = end;
    return 2;
}

void mem_init(void) {
    memman_init(&g_memman);

    if (!g_bootinfo)
        return;
    if (!g_bootinfo->memmap_phys
        || !g_bootinfo->memmap_size
        || !g_bootinfo->memmap_desc_size)
        return;

    uint64_t desc_size = g_bootinfo->memmap_desc_size;
    uint64_t desc_count = g_bootinfo->memmap_size / desc_size;

    for (uint64_t k = 0; k < desc_count; k++) {
        struct EfiMemoryDescriptor *d =
            (struct EfiMemoryDescriptor *)(g_bootinfo->memmap_phys + k * desc_size);

        if (d->type != EFI_CONVENTIONAL_MEMORY)
            continue;

        uint64_t s = d->physical_start;
        uint64_t e = s + d->number_of_pages * PAGE_SIZE;

        /* 减 R1 */
        uint64_t t1[2][2];
        int n1 = subtract_one(s, e, 0, KERNEL_LIMIT, t1);

        /* 每段再减 R2 */
        for (int i = 0; i < n1; i++) {
            uint64_t t2[2][2];
            int n2 = subtract_one(t1[i][0], t1[i][1],
                                  DISK_IMAGE_ADDR,
                                  DISK_IMAGE_ADDR + DISK_IMAGE_SIZE,
                                  t2);
            for (int j = 0; j < n2; j++) {
                if (t2[j][0] < t2[j][1])
                    memman_free(&g_memman, t2[j][0], t2[j][1] - t2[j][0]);
            }
        }
    }
}

uint64_t mem_alloc(uint64_t size) {
    return memman_alloc(&g_memman, size);
}

int mem_free(uint64_t addr, uint64_t size) {
    return memman_free(&g_memman, addr, size);
}

uint64_t mem_total(void) {
    return memman_total(&g_memman);
}