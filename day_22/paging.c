#include "bootpack.h"

#define PAGE_SIZE_2M 0x200000ULL
#define PAGE_SIZE_4K 0x1000ULL
extern BOOT_INFO *g_bootinfo;


/* 恒等映射页表，放在 .data 段中（初值为0） */
static uint64_t pml4[512] __attribute__((aligned(4096)));
static uint64_t pdpt[16][512] __attribute__((aligned(4096)));
static uint64_t pd[16][512] __attribute__((aligned(4096)));



struct SEGMENT_DESCRIPTOR {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access_right;
    uint8_t  limit_high_and_flags;
    uint8_t  base_high;
} __attribute__((packed));

static struct SEGMENT_DESCRIPTOR gdt[GDT_SIZE] __attribute__((aligned(8)));

static uint8_t gdt_ptr[10] __attribute__((aligned(8)));

void paging_init(void) {
    /* 1. 初始化恒等映射 (16GB) */
    pml4[0] = (uint64_t)pdpt[0] | 0x003; /* Present | Writable */
    
    for (int i = 0; i < 16; i++) {
        pdpt[0][i] = (uint64_t)pd[i] | 0x003;
        for (int j = 0; j < 512; j++) {
            /* 2MB 大页属性: Present | Writable | Huge Page (0x83) */
            uint64_t phys = ((uint64_t)i * 0x40000000ULL) + ((uint64_t)j * PAGE_SIZE_2M);
            pd[i][j] = phys | 0x083;
        }
    }

    /* 2. 禁用显存区域的缓存 (MMIO) */
    uint64_t fb = g_bootinfo->fb_base;
    if (fb < 0x400000000ULL) { /* 确保在 16GB 范围内 */
        int i = fb / 0x40000000ULL;
        int j = (fb % 0x40000000ULL) / PAGE_SIZE_2M;
        pd[i][j] |= 0x010; /* PCD (Page Cache Disable) */
    }

    /* 3. 切换 CR3 */
    set_cr3((uint64_t)pml4);

    /* 4. 重建 GDT */
	uint64_t *gdt64 = (uint64_t *)gdt;
    gdt64[0] = 0;                                // 空描述符
    gdt64[1] = 0x00AF9A000000FFFFULL;            // 操作系统用代码段  1*8
    gdt64[2] = 0x00CF92000000FFFFULL;            // 操作系统用数据段  2*8
    gdt64[3] = 0x00CFF2000000FFFFULL;            // 应用程序用代码段  3*8
    gdt64[4] = 0x00AFFA000000FFFFULL;            // 应用程序用数据段  4*8

    /* lgdt 期望 2字节 limit + 8字节 base */
    *(uint16_t *)&gdt_ptr[0] = sizeof(gdt) - 1;
    *(uint64_t *)&gdt_ptr[2] = (uint64_t)gdt;
    load_gdt((uint64_t)gdt_ptr);


    /* 重载 CS */
    reload_cs(1 * 8);
}

void asm_invlpg(uint64_t addr);

void map_page_4k(uint64_t vaddr, uint64_t paddr) {
    uint64_t pml4_idx = (vaddr >> 39) & 0x1FF;
    uint64_t pdpt_idx = (vaddr >> 30) & 0x1FF;
    uint64_t pd_idx   = (vaddr >> 21) & 0x1FF;
    uint64_t pt_idx   = (vaddr >> 12) & 0x1FF;

    if (!(pml4[pml4_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pml4[pml4_idx] = p | 0x003;
    }
    uint64_t *pdp = (uint64_t *)(pml4[pml4_idx] & ~0xFFF);
    if (!(pdp[pdpt_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pdp[pdpt_idx] = p | 0x003;
    }
    uint64_t *pd_table = (uint64_t *)(pdp[pdpt_idx] & ~0xFFF);
    if (!(pd_table[pd_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pd_table[pd_idx] = p | 0x003;
    }
    uint64_t *pt = (uint64_t *)(pd_table[pd_idx] & ~0xFFF);
    pt[pt_idx] = paddr | 0x003;
	
	asm_invlpg(vaddr);
	set_cr3((uint64_t)pml4);
	
	return;
}

void map_page_4k_user(uint64_t vaddr, uint64_t paddr) {
    uint64_t pml4_idx = (vaddr >> 39) & 0x1FF;
    uint64_t pdpt_idx = (vaddr >> 30) & 0x1FF;
    uint64_t pd_idx   = (vaddr >> 21) & 0x1FF;
    uint64_t pt_idx   = (vaddr >> 12) & 0x1FF;

    if (!(pml4[pml4_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pml4[pml4_idx] = p | 0x007;
    }
    uint64_t *pdp = (uint64_t *)(pml4[pml4_idx] & ~0xFFF);
    if (!(pdp[pdpt_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pdp[pdpt_idx] = p | 0x007;
    }
    uint64_t *pd_table = (uint64_t *)(pdp[pdpt_idx] & ~0xFFF);
    if (!(pd_table[pd_idx] & 1)) {
        uint64_t p = mem_alloc(PAGE_SIZE_4K);
		memset(p, 0, 512*8);
        pd_table[pd_idx] = p | 0x007;
    }
    uint64_t *pt = (uint64_t *)(pd_table[pd_idx] & ~0xFFF);
    pt[pt_idx] = paddr | 0x007;
	
	asm_invlpg(vaddr);
	set_cr3((uint64_t)pml4);
	
	return;
}

void free_high_half(void) {
    if (!(pml4[256] & 1))
        return;

    uint64_t *pdp = (uint64_t *)(pml4[256] & ~0xFFFULL);
    for (int i = 0; i < 512; i++) {
        if (!(pdp[i] & 1)) continue;
        uint64_t *pd_table = (uint64_t *)(pdp[i] & ~0xFFFULL);
        for (int j = 0; j < 512; j++) {
            if (!(pd_table[j] & 1)) continue;
            if (pd_table[j] & 0x80) continue;

            uint64_t *pt = (uint64_t *)(pd_table[j] & ~0xFFFULL);
            for (int k = 0; k < 512; k++) {
                if (pt[k] & 1) {
                    uint64_t paddr = pt[k] & ~0xFFFULL;
                    mem_free(paddr, PAGE_SIZE_4K);
                    pt[k] = 0;
                }
            }
        }
    }
    set_cr3((uint64_t)pml4);
}


void set_tss_descriptor(uint16_t sel, uint64_t base, uint32_t limit) {
    uint8_t *d = (uint8_t *)gdt + sel;
    *(uint16_t *)(d + 0) = limit & 0xFFFF;
    *(uint16_t *)(d + 2) = base & 0xFFFF;
    *(uint8_t *)(d + 4)  = (base >> 16) & 0xFF;
    *(uint8_t *)(d + 5)  = 0x89;              /* P=1, DPL=0, S=0, Type=9 */
    *(uint8_t *)(d + 6)  = ((limit >> 16) & 0x0F);
    *(uint8_t *)(d + 7)  = (base >> 24) & 0xFF;

    *(uint32_t *)(d + 8)  = (uint32_t)(base >> 32);
    *(uint32_t *)(d + 12) = 0;
}

void enable_tss(uint16_t sel){
	/* LTR要求源描述符的type必须为0x9（可用）
	 * LTR成功后，会自动将其改为0xb（正在使用）
	 * 由于我们采用软件切换，LTR前需要手动重置 */
	uint8_t *d=(uint8_t *)gdt+sel;
	d[5]&=0xf0;
	d[5]|=0x09;
}