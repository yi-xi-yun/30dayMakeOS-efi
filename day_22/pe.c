#include "bootpack.h"

#define PE_BASE 0xffff800000000000ULL

void map_page_4k(uint64_t vaddr, uint64_t paddr);
void map_page_4k_user(uint64_t vaddr, uint64_t paddr);

extern BOOT_INFO *g_bootinfo;

/* 将虚拟地址范围内的每一页映射到物理页，并返回对应的物理地址指针 */
static void *map_and_get_ptr(uint64_t vaddr, uint64_t size) {
    uint64_t start_page = vaddr & ~0xFFFULL;
    uint64_t end_page = (vaddr + size + 0xFFF) & ~0xFFFULL;
    
    for (uint64_t addr = start_page; addr < end_page; addr += 0x1000) {
        /* 如果是高半区，且尚未映射，则动态分配 */
        if (addr >= 0xffff800000000000ULL) {
            uint64_t pml4_idx = (addr >> 39) & 0x1FF;
            uint64_t pdpt_idx = (addr >> 30) & 0x1FF;
            uint64_t pd_idx   = (addr >> 21) & 0x1FF;
            uint64_t pt_idx   = (addr >> 12) & 0x1FF;
            
            /* 检查是否已存在映射 */
            uint64_t *pml4_tbl = (uint64_t *)((uint64_t)g_bootinfo->fb_base > 0 ? 0 : 0); 
            /* 由于是当前 CR3 指向的 pml4，简单起见，我们通过分配来隐式覆盖，或者直接让 map_page_4k 处理 */
            map_page_4k_user(addr, mem_alloc(4096));
        }
    }
    return (void *)vaddr;
}

uint64_t load_pe(void *buf, uint64_t file_size) {
    uint8_t *p = (uint8_t *)buf;
	if (strncmp(buf, "MZ", 2) != 0) return 0; /* 'MZ' */
    
    /* 解析 DOS 头 */
    uint32_t pe_off = *(uint32_t *)(p + 0x3C);
    if (*(uint32_t *)(p + pe_off) != 0x00004550) return 0; /* 'PE\0\0' */
    
    /* 解析 COFF 头 */
    uint16_t num_sections = *(uint16_t *)(p + pe_off + 4 + 2);
    uint16_t opt_header_size = *(uint16_t *)(p + pe_off + 4 + 16);
    
    /* 解析 可选头 (PE32+) */
    uint64_t opt_header_off = pe_off + 24;
    uint64_t image_base = *(uint64_t *)(p + opt_header_off + 24);
    uint32_t entry_point = *(uint32_t *)(p + opt_header_off + 16);
    
    /* 遍历节表 */
    uint64_t section_off = opt_header_off + opt_header_size;
    for (int i = 0; i < num_sections; i++) {
        uint8_t *sec = p + section_off + i * 40;
        uint32_t virtual_size  = *(uint32_t *)(sec + 8);
        uint32_t virtual_addr  = *(uint32_t *)(sec + 12);
        uint32_t size_of_raw   = *(uint32_t *)(sec + 16);
        uint32_t ptr_to_raw    = *(uint32_t *)(sec + 20);
        
        if (virtual_size == 0) continue;
        
        uint64_t dest_vaddr = image_base + virtual_addr;
        
        /* 映射目标虚拟内存到物理内存 */
        uint64_t pages = (virtual_size + 0xFFF) / 0x1000;
        for (uint64_t k = 0; k < pages; k++) {
            uint64_t va = (dest_vaddr & ~0xFFFULL) + (k * 0x1000);
            uint64_t pa = mem_alloc(0x1000);
            map_page_4k_user(va, pa);
        }
        
        /* 拷贝数据 */
        uint8_t *dest = (uint8_t *)dest_vaddr;
        uint8_t *src = p + ptr_to_raw;
        for (uint32_t j = 0; j < size_of_raw; j++) {
            dest[j] = src[j];
        }
        /* 如果 VirtualSize > SizeOfRawData，说明有未初始化的 BSS 部分，填 0 */
        for (uint32_t j = size_of_raw; j < virtual_size; j++) {
            dest[j] = 0;
        }
    }
    
    return image_base + entry_point;
}