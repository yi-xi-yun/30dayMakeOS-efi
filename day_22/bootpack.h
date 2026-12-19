#ifndef BOOTINFO_H
#define BOOTINFO_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define COL8_000000 0x00000000
#define COL8_C6C6C6 0x00C6C6C6
#define COL8_FFFFFF 0x00FFFFFF
#define COL8_848484 0x00848484
#define COL8_008484 0x00008484
#define COL8_000084 0x00000084

#define		ADR_IDT		0x00270000

#define		PIC0_ICW1	0x0020
#define		PIC0_OCW2	0x0020
#define		PIC0_IMR 	0x0021
#define		PIC0_ICW2	0x0021
#define		PIC0_ICW3	0x0021
#define		PIC0_ICW4	0x0021
#define		PIC1_ICW1	0x00a0
#define		PIC1_OCW2	0x00a0
#define		PIC1_IMR 	0x00a1
#define		PIC1_ICW2	0x00a1
#define		PIC1_ICW3	0x00a1
#define		PIC1_ICW4	0x00a1

typedef struct {
    uint64_t magic;              /* 0x00 */
    uint64_t fb_base;            /* 0x08 */
    uint64_t fb_size;            /* 0x10 */
    uint32_t hres;               /* 0x18 */
    uint32_t vres;               /* 0x1C */
    uint32_t ppsl;               /* 0x20 */
    uint32_t pixel_format;       /* 0x24 */
    uint32_t red_mask;           /* 0x28 */
    uint32_t green_mask;         /* 0x2C */
    uint32_t blue_mask;          /* 0x30 */
    uint32_t _pad0;              /* 0x34 显式对齐到 asm 偏移 */
    uint64_t memmap_phys;        /* 0x38 */
    uint64_t memmap_size;        /* 0x40 */
    uint64_t memmap_desc_size;   /* 0x48 */
    uint32_t memmap_desc_ver;    /* 0x50 */
    uint32_t _pad1;              /* 0x54 结构体总大小 0x58 */
} BOOT_INFO;

void io_hlt(void);
void io_cli(void);
void io_sti(void);
void io_stihlt(void);

int get_cs();
int get_ds();
int get_ss();


union InterruptDescriptorAttribute {
    uint16_t data;
    struct {
        uint16_t interrupt_stack_table : 3;
        uint16_t : 5;
        uint16_t type : 4;
        uint16_t : 1;
        uint16_t descriptor_privilege_level : 2;
        uint16_t present : 1;
    } __attribute__((packed)) bits;
} __attribute__((packed));

struct InterruptDescriptor {
    uint16_t offset_low;
    uint16_t segment_selector;
    union InterruptDescriptorAttribute attr;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed));

struct FIFO8 {
    unsigned char *buf;
    int p;      
    int q;      
    int size;   
    int free;   
    int flags;  
};

void fifo8_init(struct FIFO8 *fifo, int size, unsigned char *buf);
int fifo8_put(struct FIFO8 *fifo, unsigned char data);
int fifo8_get(struct FIFO8 *fifo);
int fifo8_status(struct FIFO8 *fifo);

#define PORT_KEYDAT           0x0060
#define PORT_KEYSTA           0x0064
#define PORT_KEYCMD           0x0064
#define KEYSTA_SEND_NOTREADY  0x02
#define KEYCMD_WRITE_MODE     0x60
#define KBC_MODE              0x47
#define KEYCMD_SENDTO_MOUSE   0xd4
#define MOUSECMD_ENABLE       0xf4

struct MOUSE_DEC {
    unsigned char buf[3], phase;
    int x, y, btn;
};

#define PAGE_SIZE           0x1000ULL
#define PAGE_MASK           (PAGE_SIZE - 1)
#define MEM_ALIGN_UP(x)     (((uint64_t)(x) + PAGE_MASK) & ~PAGE_MASK)

/* 
 *
 * 0x0000000 - 0x00FFFFF  低 1MB（BIOS/UEFI 保留）
 * 0x0100000 - 0x01FEFFF  asmhead 原始字节（作废）
 * 0x01FF000 - 0x01FFFFF  内核临时栈
 * 0x0200000 - 0x05FFFFF  kernel 预留 4MB
 * 0x0600000 - 0x0FFFFFF  memman 可用
 * 0x1000000 - 0x2FFFFFF  磁盘映像副本 32MB（与 efi.img 一致）
 * 0x3000000 - 物理上界    memman 可用
 *
 */
#define KERNEL_BASE         0x0000000000200000ULL
#define KERNEL_RESERVED     0x0000000000400000ULL
#define KERNEL_LIMIT        (KERNEL_BASE + KERNEL_RESERVED)
#define DISK_IMAGE_ADDR     0x0000000001000000ULL
#define DISK_IMAGE_SIZE     0x0000000002000000ULL

/* UEFI内存描述符（与UEFI规范EFI_MEMORY_DESCRIPTOR一致，每个40字节）*/
#define EFI_CONVENTIONAL_MEMORY  7

struct EfiMemoryDescriptor {
    uint32_t type;
    uint32_t pad;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
};

#define MEMMAN_FREES 256

struct FREEINFO {
    uint64_t addr;
    uint64_t size;
};

struct MEMMAN {
    int frees;
    int maxfrees;
    uint64_t lostsize;
    int losts;
    struct FREEINFO free[MEMMAN_FREES];
};

void     memman_init(struct MEMMAN *man);
uint64_t memman_total(struct MEMMAN *man);
uint64_t memman_alloc(struct MEMMAN *man, uint64_t size);
int      memman_free(struct MEMMAN *man, uint64_t addr, uint64_t size);

void     mem_init(void);
uint64_t mem_alloc(uint64_t size);
int      mem_free(uint64_t addr, uint64_t size);
uint64_t mem_total(void);

#define MAX_SHEETS      256
#define SHEET_USE       1

/* 透明色：带alpha的纯白，与任何有效像素0x00RRGGBB都不相等 */
#define SHEET_COL_INV   0xFFFFFFFFu


struct SHEET {
    uint32_t *buf;
    int bxsize, bysize;
    int vx0, vy0;
    uint32_t col_inv;
    int height;
    int flags;
    struct SHTCTL *ctl;     /* 所属控制器（08c 新增） */
};

struct SHTCTL {
    uint32_t *vram;
    unsigned char *map;     /* 08h：每屏幕像素记录最上层 sid（0..255） */
    int xsize, ysize;
    int ppsl;
    int top;
    struct SHEET *sheets[MAX_SHEETS];
    struct SHEET sheets0[MAX_SHEETS];
};

struct SHTCTL *shtctl_init(uint32_t *vram, int xsize, int ysize, int ppsl);
struct SHEET  *sheet_alloc(struct SHTCTL *ctl);
void sheet_setbuf(struct SHEET *sht, uint32_t *buf,
                            int xsize, int ysize, uint32_t col_inv);
void sheet_updown(struct SHEET *sht, int height);
void sheet_refresh(struct SHEET *sht, int bx0, int by0, int bx1, int by1);
void sheet_slide(struct SHEET *sht, int vx0, int vy0);
void sheet_free(struct SHEET *sht);

int  mouse_decode(struct MOUSE_DEC *mdec, unsigned char dat);
void init_mouse_cursor32(uint32_t *mouse, uint32_t bc);

void make_window8(uint32_t *buf, int xsize, int ysize, const char *title, int act);

#define MAX_TIMER            500
#define TIMER_FLAGS_ALLOC    1   
#define TIMER_FLAGS_USING    2   

#define MAX_TIMER            500
#define TIMER_FLAGS_ALLOC    1
#define TIMER_FLAGS_USING    2

struct TIMER {
    struct TIMER *next;          /*（链表）下一定时器的地址（哨兵为NULL）*/
    unsigned int timeout;        /*绝对到期时刻*/
    unsigned int flags;
    struct FIFO32 *fifo;         /*到期时写入的FIFO*/
    int data;                    /*写入FIFO的数据*/
};

struct TIMERCTL {
    unsigned int count;
    unsigned int next;
    struct TIMER *t0;
    struct TIMER timers0[MAX_TIMER];
};

extern struct TIMERCTL timerctl;

void           init_pit(void);
struct TIMER  *timer_alloc(void);
void           timer_free(struct TIMER *timer);
void           timer_init(struct TIMER *timer, struct FIFO32 *fifo, int data);
void           timer_settime(struct TIMER *timer, unsigned int timeout);

uint64_t io_load_eflags(void);
void     io_store_eflags(uint64_t eflags);

#define BOOT_INFO_MAGIC 0x424F4F54

#define FLAGS_OVERRUN 0x0001

int  fifo32_get(struct FIFO32 *fifo);
int  fifo32_status(struct FIFO32 *fifo);

#define MAX_TASKS      256

#define TASK_FLAG_FREE   0
#define TASK_FLAG_ALLOC  1
#define TASK_FLAG_RUN    2
#define TASK_FLAG_SLEEP  3

struct TASK_CONTEXT {
    uint64_t cr3, rip, rflags, reserved1;
    uint64_t cs, ss, fs, gs;
    uint64_t rax, rbx, rcx, rdx, rdi, rsi, rsp, rbp;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
} __attribute__((packed));

#define MAX_TASKS       256
#define MAX_TASKS_LV    100
#define MAX_TASKLEVELS  10


struct FIFO32 {
    int *buf;
    int p, q, size, free, flags;
    struct TASK *task;
};

struct TSS {
	uint32_t reserved1;
	uint64_t rsp0, rsp1, rsp2;
	uint64_t reserved2;
	uint64_t ist1, ist2, ist3, ist4, ist5, ist6, ist7;
	uint64_t reserved3;
	uint16_t reserved4;
	uint16_t iomap;
} __attribute__((packed));

#define GDT_TSS_START    5
#define GDT_SIZE         (GDT_TSS_START + 2 * MAX_TASKS)

struct TASK {
    int flags;
    int priority;      
    int level;         
	struct FIFO32 fifo;
    struct TASK_CONTEXT ctx;
	struct CONSOLE *cons;
	struct TSS tss;
	uint16_t sel;  /* tss的段选择符 */
};

struct TASKLEVEL {
    int running;       
    int now;           
    struct TASK *tasks[MAX_TASKS_LV];
};

struct TASKCTL {
    int now_lv;         
    char lv_change;     
    struct TASKLEVEL level[MAX_TASKLEVELS];
    struct TASK tasks0[MAX_TASKS];
};

void task_idle(void);
void task_switchsub(void);
struct TASK *task_init(void);
struct TASK *task_alloc(void);
void task_run(struct TASK *task, int level, int priority);
void task_switch(void);
void task_remove(struct TASK *task);
void task_sleep(struct TASK *task);



void fifo32_init(struct FIFO32 *fifo, int size, int *buf, struct TASK *task);

void console_task(struct SHEET *sheet);

void make_wtitle8(uint32_t *buf, int xsize, const char *title, int act);
struct TASK *task_now(void);

#define KEYCMD_LED 0xed

#define CONS_WIN_W       (640 + 16)                         
#define CONS_WIN_H       (384 + 36)                          
#define CONS_PAD_X       8                             
#define CONS_PAD_Y       28                            
#define CONS_TXT_W       (CONS_WIN_W - 2 * CONS_PAD_X) 
#define CONS_TXT_H       (CONS_WIN_H - CONS_PAD_Y - 8) 

#define CONS_INPUT_X     (CONS_PAD_X + 8)


void fat_init(void);


struct FAT_BPB {
    uint8_t  jmp_boot[3];              /* 0x00 */
    uint8_t  oem_name[8];              /* 0x03 */
    uint16_t bytes_per_sector;         /* 0x0B */
    uint8_t  sectors_per_cluster;      /* 0x0D */
    uint16_t reserved_sector_count;    /* 0x0E */
    uint8_t  num_fats;                 /* 0x10 */
    uint16_t root_entry_count;         /* 0x11 */
    uint16_t total_sectors_16;         /* 0x13 */
    uint8_t  media;                    /* 0x15 */
    uint16_t fat_size_16;              /* 0x16 */
    uint16_t sectors_per_track;        /* 0x18 */
    uint16_t num_heads;                /* 0x1A */
    uint32_t hidden_sectors;           /* 0x1C */
    uint32_t total_sectors_32;         /* 0x20 */
} __attribute__((packed));

struct FAT_DIRENT {
    uint8_t  name[11];
    uint8_t  attr;
    uint8_t  nt_res;
    uint8_t  crt_time_tenth;
    uint16_t crt_time;
    uint16_t crt_date;
    uint16_t lst_acc_date;
    uint16_t fst_clus_hi;
    uint16_t wrt_time;
    uint16_t wrt_date;
    uint16_t fst_clus_lo;
    uint32_t file_size;
} __attribute__((packed));

#define FAT_ATTR_DIRECTORY  0x10
#define FAT_ATTR_LONG_NAME  0x0F

struct CONSOLE {
    struct SHEET *sht;           
    int cur_x, cur_y;            
    int cur_c;                   
    uint32_t current_dir_cluster;
    char current_path[256];
	int ret_val;
};

void cons_putchar(struct CONSOLE *cons, int chr, char move);
void cons_newline(struct CONSOLE *cons);
void cons_putstr(struct CONSOLE *cons, const char *s);
void cons_runcmd(char *cmdline, struct CONSOLE *cons);
void cmd_type(struct CONSOLE *cons, const char *filename);
int  cmd_change_dir(struct CONSOLE *cons, const char *dirname);
void cmd_dir(struct CONSOLE *cons);

void fat_load_file(struct FAT_DIRENT *entry, void *buf);

void set_tss_descriptor(uint16_t sel, uint64_t base, uint32_t limit);
void enable_tss(uint16_t sel);
void load_tr(uint16_t sel);

uint64_t load_pe(void *buf, uint64_t file_size);
void free_high_half(void);
void start_app(uint64_t rip, uint64_t rsp, uint64_t *tss_rsp0);
void end_app(void);

#endif