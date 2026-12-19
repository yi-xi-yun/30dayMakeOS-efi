#include "bootpack.h"

#define WINDOW_TITLEBAR_H   20 

void box_fill32(uint32_t *vram, int ppsl, uint32_t color, int x0, int y0, int x1, int y1) {
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            vram[y * ppsl + x] = color;
        }
    }
}

void put_font32(uint32_t *vram, int ppsl, int x, int y, uint32_t color, const unsigned char *font) {
    for (int i = 0; i < 16; i++) {
        unsigned char d = font[i];
        uint32_t *p = vram + (y + i) * ppsl + x;
        
        if ((d & 0x80) != 0) p[0] = color;
        if ((d & 0x40) != 0) p[1] = color;
        if ((d & 0x20) != 0) p[2] = color;
        if ((d & 0x10) != 0) p[3] = color;
        if ((d & 0x08) != 0) p[4] = color;
        if ((d & 0x04) != 0) p[5] = color;
        if ((d & 0x02) != 0) p[6] = color;
        if ((d & 0x01) != 0) p[7] = color;
    }
}


extern const char _binary_hankaku_bin_start[];

void put_fonts32_asc(uint32_t *vram, int ppsl, int x, int y, uint32_t color, const char *s) {
    
    for (; *s != '\0'; s++) {
        put_font32(vram, ppsl, x, y, color, _binary_hankaku_bin_start + (unsigned char)(*s) * 16);
        x += 8;
    }
}

BOOT_INFO *g_bootinfo;
int g_memtotal;

void fatal_error(void){
	box_fill32(g_bootinfo->fb_base, g_bootinfo->ppsl, COL8_000000, 0, 0, 40 * 8 - 1, 15);
	put_fonts32_asc(g_bootinfo->fb_base, g_bootinfo->ppsl, 0, 0, COL8_FFFFFF, "INT 0D: General Protected Exception.");
}


void init_screen(uint32_t *vram, int ppsl, int xsize, int ysize) {
    box_fill32(vram, ppsl, COL8_008484, 0, 0, xsize - 1, ysize - 29);
    box_fill32(vram, ppsl, COL8_C6C6C6, 0, ysize - 28, xsize - 1, ysize - 28);
    box_fill32(vram, ppsl, COL8_FFFFFF, 0, ysize - 27, xsize - 1, ysize - 27);
    box_fill32(vram, ppsl, COL8_C6C6C6, 0, ysize - 26, xsize - 1, ysize - 1);

    box_fill32(vram, ppsl, COL8_FFFFFF, 3, ysize - 24, 59, ysize - 24);
    box_fill32(vram, ppsl, COL8_FFFFFF, 2, ysize - 24, 2, ysize - 4);
    box_fill32(vram, ppsl, COL8_848484, 3, ysize - 4, 59, ysize - 4);
    box_fill32(vram, ppsl, COL8_848484, 59, ysize - 23, 59, ysize - 5);
    box_fill32(vram, ppsl, COL8_000000, 2, ysize - 4, 59, ysize - 3);
    box_fill32(vram, ppsl, COL8_000000, 60, ysize - 24, 60, ysize - 3);

    box_fill32(vram, ppsl, COL8_848484, xsize - 47, ysize - 24, xsize - 4, ysize - 24);
    box_fill32(vram, ppsl, COL8_848484, xsize - 47, ysize - 23, xsize - 47, ysize - 4);
    box_fill32(vram, ppsl, COL8_FFFFFF, xsize - 47, ysize - 3, xsize - 4, ysize - 3);
    box_fill32(vram, ppsl, COL8_FFFFFF, xsize - 3, ysize - 24, xsize - 3, ysize - 3);
}


struct FIFO32 *keyfifo;
int keydata0;
struct FIFO32 *mousefifo;
int mousedata0;

void wait_KBC_sendready(void) {
    for (;;) {
        if ((io_in8(PORT_KEYSTA) & KEYSTA_SEND_NOTREADY) == 0)
            break;
    }
}

void init_keyboard(struct FIFO32 *fifo, int data0) {
    keyfifo  = fifo;
    keydata0 = data0;
    wait_KBC_sendready();
    io_out8(PORT_KEYCMD, KEYCMD_WRITE_MODE);
    wait_KBC_sendready();
    io_out8(PORT_KEYDAT, KBC_MODE);
}

void enable_mouse(struct FIFO32 *fifo, int data0, struct MOUSE_DEC *mdec) {
    mousefifo  = fifo;
    mousedata0 = data0;
    wait_KBC_sendready();
    io_out8(PORT_KEYCMD, KEYCMD_SENDTO_MOUSE);
    wait_KBC_sendready();
    io_out8(PORT_KEYDAT, MOUSECMD_ENABLE);
    mdec->phase = 0;
}

int mouse_decode(struct MOUSE_DEC *mdec, unsigned char dat) {
    if (mdec->phase == 0) {
        if (dat == 0xFA) {
            mdec->phase = 1;
        }
        return 0;
    }
    if (mdec->phase == 1) {
        if ((dat & 0xC8) == 0x08) {
            mdec->buf[0] = dat;
            mdec->phase = 2;
        }
        return 0;
    }
    if (mdec->phase == 2) {
        mdec->buf[1] = dat;
        mdec->phase = 3;
        return 0;
    }
    if (mdec->phase == 3) {
        mdec->buf[2] = dat;
        mdec->phase = 1;

        mdec->btn = mdec->buf[0] & 0x07;
        mdec->x = mdec->buf[1];
        mdec->y = mdec->buf[2];

        if ((mdec->buf[0] & 0x10) != 0) {
            mdec->x |= 0xFFFFFF00;
        }
        if ((mdec->buf[0] & 0x20) != 0) {
            mdec->y |= 0xFFFFFF00;
        }

        mdec->y = -mdec->y; 
        return 1;
    }
    return -1;
}

void init_mouse_cursor32(uint32_t *mouse, uint32_t bc) {
    static char cursor[16][16] = {
        "**************..",
        "*OOOOOOOOOOO*...",
        "*OOOOOOOOOO*....",
        "*OOOOOOOOO*.....",
        "*OOOOOOOO*......",
        "*OOOOOOO*.......",
        "*OOOOOOO*.......",
        "*OOOOOOOO*......",
        "*OOOO**OOO*.....",
        "*OOO*..*OOO*....",
        "*OO*....*OOO*...",
        "*O*......*OOO*..",
        "**........*OOO*.",
        "*..........*OOO*",
        "............*OO*",
        ".............***"
    };

    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            if (cursor[y][x] == '*') {
                mouse[y * 16 + x] = 0x00000000; // 黑色边框
            }
            if (cursor[y][x] == 'O') {
                mouse[y * 16 + x] = 0x00FFFFFF; // 白色填充
            }
            if (cursor[y][x] == '.') {
                mouse[y * 16 + x] = bc;         // 背景色（透明）
            }
        }
    }
}

// 32位色块绘制 (用于把鼠标画在屏幕上)
void put_block32(uint32_t *vram, int ppsl, int pxsize, int pysize,
                 int px0, int py0, uint32_t *buf, int bxsize) {
    for (int y = 0; y < pysize; y++) {
        for (int x = 0; x < pxsize; x++) {
            vram[(py0 + y) * ppsl + (px0 + x)] = buf[y * bxsize + x];
        }
    }
}

void make_window8(uint32_t *buf, int xsize, int ysize, const char *title, int act) {
  static char closebtn[14][16] = {
      "OOOOOOOOOOOOOOO@",
      "OQQQQQQQQQQQQQ$@",
      "OQQQQQQQQQQQQQ$@",
      "OQQQ@@QQQQ@@QQ$@",
      "OQQQQ@@QQ@@QQQ$@",
      "OQQQQQ@@@@QQQQ$@",
      "OQQQQQQ@@QQQQQ$@",
      "OQQQQQ@@@@QQQQ$@",
      "OQQQQ@@QQ@@QQQ$@",
      "OQQQ@@QQQQ@@QQ$@",
      "OQQQQQQQQQQQQQ$@",
      "OQQQQQQQQQQQQQ$@",
      "O$$$$$$$$$$$$$$@",
      "@@@@@@@@@@@@@@@@"};

    /* 外框：上灰、左灰，右内阴影、右外黑，下内阴影、下外黑 */
    box_fill32(buf, xsize, COL8_C6C6C6, 0,        0,        xsize - 1, 0);
    box_fill32(buf, xsize, COL8_FFFFFF, 1,        1,        xsize - 2, 1);
    box_fill32(buf, xsize, COL8_C6C6C6, 0,        0,        0,         ysize - 1);
    box_fill32(buf, xsize, COL8_FFFFFF, 1,        1,        1,         ysize - 2);
    box_fill32(buf, xsize, COL8_848484, xsize - 2, 1,       xsize - 2, ysize - 2);
    box_fill32(buf, xsize, COL8_000000, xsize - 1, 0,       xsize - 1, ysize - 1);
    box_fill32(buf, xsize, COL8_848484, 1,        ysize - 2, xsize - 2, ysize - 2);
    box_fill32(buf, xsize, COL8_000000, 0,        ysize - 1, xsize - 1, ysize - 1);

    /* 内部背景 */
    box_fill32(buf, xsize, COL8_C6C6C6, 2, 2, xsize - 3, ysize - 3);

    uint32_t tc, tbc;
    if (act != 0) {
        tc = COL8_FFFFFF;
        tbc = COL8_000084;
    } else {
        tc = COL8_C6C6C6;
        tbc = COL8_848484;
    }

    /* 标题栏 */
    box_fill32(buf, xsize, tbc, 2, 2, xsize - 3, 19);
    put_fonts32_asc(buf, xsize, 24, 4, tc, title);

    /* 关闭按钮 */
    for (int y = 0; y < 14; y++) {
        for (int x = 0; x < 16; x++) {
            char c = closebtn[y][x];
            uint32_t color;
            if      (c == '@') color = COL8_000000;
            else if (c == '$') color = COL8_848484;
            else if (c == 'Q') color = COL8_C6C6C6;
            else               color = COL8_FFFFFF;
            buf[(5 + y) * xsize + (xsize - 21 + x)] = color;
        }
    }
}

void make_wtitle8(uint32_t *buf, int xsize, const char *title, int act) {
    static const char closebtn[14][16] = {
        "OOOOOOOOOOOOOOO@",
        "OQQQQQQQQQQQQQ$@",
        "OQQQQQQQQQQQQQ$@",
        "OQQQ@@QQQQ@@QQ$@",
        "OQQQQ@@QQ@@QQQ$@",
        "OQQQQQ@@@@QQQQ$@",
        "OQQQQQQ@@QQQQQ$@",
        "OQQQQQ@@@@QQQQ$@",
        "OQQQQ@@QQ@@QQQ$@",
        "OQQQ@@QQQQ@@QQ$@",
        "OQQQQQQQQQQQQQ$@",
        "OQQQQQQQQQQQQQ$@",
        "O$$$$$$$$$$$$$$@",
        "@@@@@@@@@@@@@@@@",
    };

    uint32_t tc, tbc;
    if (act != 0) {
        tc  = COL8_FFFFFF;
        tbc = COL8_000084;
    } else {
        tc  = COL8_C6C6C6;
        tbc = COL8_848484;
    }

    box_fill32(buf, xsize, tbc, 2, 2, xsize - 3, 19);
    put_fonts32_asc(buf, xsize, 24, 4, tc, title);

    for (int y = 0; y < 14; y++) {
        for (int x = 0; x < 16; x++) {
            char c = closebtn[y][x];
            uint32_t color;
            if      (c == '@') color = COL8_000000;
            else if (c == '$') color = COL8_848484;
            else if (c == 'Q') color = COL8_C6C6C6;
            else               color = COL8_FFFFFF;
            buf[(5 + y) * xsize + (xsize - 21 + x)] = color;
        }
    }
}


static char keytable[0x54] = {
    0, 0,    '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-',  '=',
    0, 0,    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '[',  ']',
    0, 0,    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ';', '\'', '`',
    0, '\\', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', ',', '.', '/', 0,    '*',
    0, ' ',  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    0,
    0, '7',  '8', '9', '-', '4', '5', '6', '+', '1', '2', '3', '0',  '.'};

void make_textbox8(struct SHEET *sht, int x0, int y0, int sx, int sy, uint32_t c) {
    int x1 = x0 + sx;
    int y1 = y0 + sy;
    uint32_t *buf = sht->buf;
    int bx = sht->bxsize;

    box_fill32(buf, bx, COL8_848484, x0 - 2, y0 - 3, x1 + 1, y0 - 3);
    box_fill32(buf, bx, COL8_848484, x0 - 3, y0 - 3, x0 - 3, y1 + 1);
    box_fill32(buf, bx, COL8_FFFFFF, x0 - 3, y1 + 2, x1 + 1, y1 + 2);
    box_fill32(buf, bx, COL8_FFFFFF, x1 + 2, y0 - 3, x1 + 2, y1 + 2);
    box_fill32(buf, bx, COL8_000000, x0 - 1, y0 - 2, x1 + 0, y0 - 2);
    box_fill32(buf, bx, COL8_000000, x0 - 2, y0 - 2, x0 - 2, y1 + 0);
    box_fill32(buf, bx, COL8_C6C6C6, x0 - 2, y1 + 1, x1 + 0, y1 + 1);
    box_fill32(buf, bx, COL8_C6C6C6, x1 + 1, y0 - 2, x1 + 1, y1 + 1);
    box_fill32(buf, bx, c,           x0 - 1, y0 - 1, x1 + 0, y1 + 0);
}


void putfonts8_asc_sht(struct SHEET *sht, int x, int y,
                       uint32_t color, uint32_t back, const char *s, int l) {
    box_fill32(sht->buf, sht->bxsize, back, x, y, x + l * 8 - 1, y + 15);
    put_fonts32_asc(sht->buf, sht->bxsize, x, y, color, s);
    sheet_refresh(sht, x, y, x + l * 8, y + 16);
}


static char keytable0[] = {
    0,   0,   '1', '2', '3', '4', '5', '6', '7', '8', '9',  '0', '-', '=',  0,
    0,   'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P',  '[', ']', 0,    0,
    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ';', '\'', '`', 0,   '\\', 'Z',
    'X', 'C', 'V', 'B', 'N', 'M', ',', '.', '/', 0,   '*',  0,   ' ', 0,    0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    '7', '8', '9',  '-',
    '4', '5', '6', '+', '1', '2', '3', '0', '.', 0,   0,    0,   0,   0,    0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,    0,   0,   0,    0,
    0,   0,   0,   0,   0,   0,   0,   0};

static char keytable1[] = {
    0,   0,   '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', 0,
    0,   'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', 0,   0,
    'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0,   '|', 'Z',
    'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,   '*', 0,   ' ', 0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   '7', '8', '9', '-',
    '4', '5', '6', '+', '1', '2', '3', '0', '.', 0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0};

struct TASK *g_task_cons;
struct SHTCTL *g_shtctl;

void kernel_main(BOOT_INFO *boot_info) {
    if (boot_info->magic != BOOT_INFO_MAGIC) goto fail;
    g_bootinfo = boot_info;

    uint32_t *vram = (uint32_t *)boot_info->fb_base;
    int xsize = boot_info->hres;
    int ysize = boot_info->vres;
    int ppsl  = boot_info->ppsl;

	paging_init();
	
    mem_init();
	fat_init();
	g_memtotal = (unsigned int)mem_total();

    struct SHTCTL *shtctl = shtctl_init(vram, xsize, ysize, ppsl);
    if (shtctl == 0) goto fail;
	g_shtctl = shtctl;

    struct SHEET *sht_back  = sheet_alloc(shtctl);
    struct SHEET *sht_win   = sheet_alloc(shtctl);
    struct SHEET *sht_cons  = sheet_alloc(shtctl);
    struct SHEET *sht_mouse = sheet_alloc(shtctl);
    if (!sht_back || !sht_win || !sht_cons || !sht_mouse) goto fail;

    uint64_t back_phys  = mem_alloc((uint64_t)xsize * ysize * 4);
    uint64_t win_phys   = mem_alloc(144ULL * 52 * 4);
    uint64_t cons_phys  = mem_alloc(CONS_WIN_W * CONS_WIN_H * 4);
    uint64_t mouse_phys = mem_alloc(16ULL * 16 * 4);

    uint32_t *buf_back  = (uint32_t *)back_phys;
    uint32_t *buf_win   = (uint32_t *)win_phys;
    uint32_t *buf_cons  = (uint32_t *)cons_phys;
    uint32_t *buf_mouse = (uint32_t *)mouse_phys;

    sheet_setbuf(sht_back,  buf_back,  xsize, ysize, SHEET_COL_INV);
    sheet_setbuf(sht_win,   buf_win,   144,   52,    SHEET_COL_INV);
    sheet_setbuf(sht_cons,  buf_cons,  CONS_WIN_W,   CONS_WIN_H,   SHEET_COL_INV);
    sheet_setbuf(sht_mouse, buf_mouse, 16,    16,    SHEET_COL_INV);

    init_screen(buf_back, xsize, xsize, ysize);
    init_mouse_cursor32(buf_mouse, SHEET_COL_INV);
	
    make_window8(buf_win, 144, 52, "task_a", 1);
    make_window8(buf_cons, CONS_WIN_W, CONS_WIN_H, "console", 0);
    make_textbox8(sht_win, 8, 28, 128, 16, COL8_FFFFFF);
    make_textbox8(sht_cons, 8, 28, CONS_TXT_W, CONS_TXT_H, COL8_000000);

    int cursor_x = 8;
    int cursor_c = COL8_FFFFFF;

    init_idt();
    init_pit();
    io_out8(PIC0_IMR, 0xf8);
    io_out8(PIC1_IMR, 0xef);

    struct TASK *task_a = task_init();
	
	struct TIMER *timer3 = timer_alloc();
    timer_init(timer3, &task_a->fifo, 1);
    timer_settime(timer3, 50);

    static struct FIFO32 fifo;
    static int fifobuf[128];
    fifo32_init(&task_a->fifo, 128, fifobuf, task_a);

    init_keyboard(&task_a->fifo, 256);
    static struct MOUSE_DEC mdec;
    enable_mouse(&task_a->fifo, 512, &mdec);

    struct TASK *task_cons = task_alloc();
    uint64_t cons_stack_phys = mem_alloc(64 * 1024);
    uint64_t cons_stack_top = cons_stack_phys + 64 * 1024;
    memset(&task_cons->ctx, 0, sizeof(struct TASK_CONTEXT));
    task_cons->ctx.cr3    = get_cr3();
    task_cons->ctx.rsp    = (cons_stack_top & ~0xfULL) - 8;
    task_cons->ctx.rip    = (uint64_t)console_task;
    task_cons->ctx.rcx    = (uint64_t)sht_cons;
    task_cons->ctx.rflags = 0x202;
    task_cons->ctx.cs     = get_cs();
    task_cons->ctx.ss     = get_ss();
    task_cons->ctx.fs     = get_ss();
    task_cons->ctx.gs     = get_ss();
    task_run(task_cons, 2, 2);

    int mx = (xsize - 16) / 2;
    int my = (ysize - 28 - 16) / 2;

    sheet_slide(sht_back,  0, 0);
    sheet_slide(sht_cons, 32, 4);
    sheet_slide(sht_win,  64, 56);
    sheet_slide(sht_mouse, mx, my);
    sheet_updown(sht_back,  0);
    sheet_updown(sht_cons,  1);
    sheet_updown(sht_win,   2);
    sheet_updown(sht_mouse, 3);

    char s[40];
    sprintf(s, "%3d, %3d", mx, my);
    putfonts8_asc_sht(sht_back, 0, 0, COL8_FFFFFF, COL8_008484, s, 10);
    sprintf(s, "mem: %d MB free",
            (int)(mem_total() / (1024ULL * 1024ULL)));
    putfonts8_asc_sht(sht_back, 0, 48, COL8_FFFFFF, COL8_008484, s, 18);

    /*初始光标*/
    box_fill32(buf_win, 144, cursor_c, cursor_x, 28, cursor_x + 7, 43);
    sheet_refresh(sht_win, cursor_x, 28, cursor_x + 8, 44);

    /*键盘LED*/
    static struct FIFO32 keycmd;
    static int keycmd_buf[32];
    fifo32_init(&keycmd, 32, keycmd_buf, 0);
    int keycmd_wait = -1;

    int key_to = 0;                      /* 0=task_a, 1=console */
    int key_shift = 0;
    int key_leds = 0;                    /* 初始假设所有锁定键关闭 */

    /* 初始化LED状态 */
    fifo32_put(&keycmd, KEYCMD_LED);
    fifo32_put(&keycmd, key_leds);

    int mmx = -1, mmy = -1;
    struct SHEET *drag_sht = 0;

    for (;;) {
        if (fifo32_status(&keycmd) > 0 && keycmd_wait < 0) {
            keycmd_wait = fifo32_get(&keycmd);
            wait_KBC_sendready();
            io_out8(PORT_KEYDAT, keycmd_wait);
        }

        io_cli();
        if (fifo32_status(&task_a->fifo) == 0) {
            task_sleep(task_a);
            io_sti();
        } else {
            int i = fifo32_get(&task_a->fifo);
            io_sti();

            if (256 <= i && i <= 511) {         /* 键盘 */
                sprintf(s, "%02X", i - 256);
                putfonts8_asc_sht(sht_back, 0, 16,
                                  COL8_FFFFFF, COL8_008484, s, 2);

                if (i < 0x80 + 256) {
                    if (key_shift == 0)
                        s[0] = keytable0[i - 256];
                    else
                        s[0] = keytable1[i - 256];
                } else {
                    s[0] = 0;
                }

                /* CapsLock 处理 */
                if ('A' <= s[0] && s[0] <= 'Z') {
                    if (((key_leds & 4) == 0 && key_shift == 0) ||
                        ((key_leds & 4) != 0 && key_shift != 0)) {
                        s[0] += 0x20;
                    }
                }

                if (s[0] != 0) {
                    if (key_to == 0) {
                        if (cursor_x < 128) {
                            s[1] = 0;
                            putfonts8_asc_sht(sht_win, cursor_x, 28,
                                              COL8_000000, COL8_FFFFFF, s, 1);
                            cursor_x += 8;
                        }
                    } else {
                        fifo32_put(&task_cons->fifo, s[0] + 256);
                    }
                }

                if (i == 256 + 0x0e) {          /* 退格 */
                    if (key_to == 0) {
                        if (cursor_x > 8) {
                            putfonts8_asc_sht(sht_win, cursor_x, 28,
                                              COL8_000000, COL8_FFFFFF, " ", 1);
                            cursor_x -= 8;
                        }
                    } else {
                        fifo32_put(&task_cons->fifo, 8 + 256);
                    }
                }
				
				if (i == 256 + 0x1c) {			/* Enter */
					if (key_to == 0) {
					} else{
						fifo32_put(&task_cons->fifo, 10 + 256);
					}
				}

				if (i == 256 + 0x0f) {          /* Tab */
					if (key_to == 0) {
						key_to = 1;
						make_wtitle8(buf_win,  sht_win->bxsize,  "task_a", 0);
						make_wtitle8(buf_cons, sht_cons->bxsize, "console", 1);
						cursor_c = -1;                     /* 主窗口光标 OFF */
						box_fill32(buf_win, sht_win->bxsize, COL8_FFFFFF,
								   cursor_x, 28, cursor_x + 7, 43);
						fifo32_put(&task_cons->fifo, 2);   /* 控制台光标 ON */
					} else {
						key_to = 0;
						make_wtitle8(buf_win,  sht_win->bxsize,  "task_a", 1);
						make_wtitle8(buf_cons, sht_cons->bxsize, "console", 0);
						cursor_c = COL8_000000;            /* 主窗口光标 ON */
						fifo32_put(&task_cons->fifo, 3);   /* 控制台光标 OFF */
					}
					sheet_refresh(sht_win,  0, 0, sht_win->bxsize,  21);
					sheet_refresh(sht_cons, 0, 0, sht_cons->bxsize, 21);
				}

                if (i == 256 + 0x2a) key_shift |= 1;   /* 左 Shift */
                if (i == 256 + 0x36) key_shift |= 2;   /* 右 Shift */
                if (i == 256 + 0xaa) key_shift &= ~1;  /* 左 Shift 抬起 */
                if (i == 256 + 0xb6) key_shift &= ~2;  /* 右 Shift 抬起 */

                if (i == 256 + 0x3a) {                 /* CapsLock */
                    key_leds ^= 4;
                    fifo32_put(&keycmd, KEYCMD_LED);
                    fifo32_put(&keycmd, key_leds);
                }
                if (i == 256 + 0x45) {                 /* NumLock */
                    key_leds ^= 2;
                    fifo32_put(&keycmd, KEYCMD_LED);
                    fifo32_put(&keycmd, key_leds);
                }
                if (i == 256 + 0x46) {                 /* ScrollLock */
                    key_leds ^= 1;
                    fifo32_put(&keycmd, KEYCMD_LED);
                    fifo32_put(&keycmd, key_leds);
                }

                if (i == 256 + 0xfa) keycmd_wait = -1;
                if (i == 256 + 0xfe) {
                    wait_KBC_sendready();
                    io_out8(PORT_KEYDAT, keycmd_wait);
                }
				
				/* 强制结束 */
				if (i == 256 + 0x3b && key_shift != 0 && g_task_cons->tss.rsp0 != 0){
					struct CONSOLE *cons = g_task_cons->cons;
					cons_putstr(cons, "\nBreak(key):\n");
					io_cli();
					cons->ret_val = 1;
					g_task_cons->ctx.rax = (uint64_t)&g_task_cons->tss.rsp0;
					g_task_cons->ctx.rip = (uint64_t)end_app;
					io_sti();
				}

				if (cursor_c >= 0) {
					box_fill32(buf_win, 144, cursor_c, cursor_x, 28, cursor_x + 7, 43);
				}
				sheet_refresh(sht_win, cursor_x, 28, cursor_x + 8, 44);

            } else if (512 <= i && i <= 767) {
                if (mouse_decode(&mdec, (unsigned char)(i - 512)) != 0) {
                    sprintf(s, "[lcr %4d %4d]", mdec.x, mdec.y);
                    if (mdec.btn & 0x01) s[1] = 'L';
                    if (mdec.btn & 0x02) s[3] = 'R';
                    if (mdec.btn & 0x04) s[2] = 'C';
                    putfonts8_asc_sht(sht_back, 32, 16,
                                      COL8_FFFFFF, COL8_008484, s, 15);

                    mx += mdec.x;
                    my += mdec.y;
                    if (mx < 0)         mx = 0;
                    if (my < 0)         my = 0;
                    if (mx > xsize - 1) mx = xsize - 1;
                    if (my > ysize - 1) my = ysize - 1;

                    sprintf(s, "%3d, %3d", mx, my);
                    putfonts8_asc_sht(sht_back, 0, 0,
                                      COL8_FFFFFF, COL8_008484, s, 10);

                    /* 窗口操作 */
                    if (mdec.btn & 0x01) {
                        if (mmx < 0) {
                            for (int j = shtctl->top - 1; j > 0; j--) {
                                struct SHEET *sht = shtctl->sheets[j];
                                int x = mx - sht->vx0;
                                int y = my - sht->vy0;
                                if (0 <= x && x < sht->bxsize &&
                                    0 <= y && y < sht->bysize) {
                                    if (sht->buf[y * sht->bxsize + x] != sht->col_inv) {
                                        if (sht != sht_mouse) {
                                            sheet_updown(sht, shtctl->top - 1);
                                            if (3 <= x && x < sht->bxsize - 3 &&
                                                3 <= y && y < WINDOW_TITLEBAR_H) {
                                                mmx = mx;
                                                mmy = my;
                                                drag_sht = sht;
                                            }
                                        }
                                        break;
                                    }
                                }
                            }
                        } else {
                            int dx = mx - mmx;
                            int dy = my - mmy;
                            sheet_slide(drag_sht,
                                        drag_sht->vx0 + dx,
                                        drag_sht->vy0 + dy);
                            mmx = mx;
                            mmy = my;
                        }
                    } else {
                        mmx = -1;
                    }

                    sheet_slide(sht_mouse, mx, my);
                }

            } else if (i <= 1) {
				if (i != 0) {
					timer_init(timer3, &task_a->fifo, 0);
					if (cursor_c >= 0) cursor_c = COL8_000000;
				} else {
					timer_init(timer3, &task_a->fifo, 1);
					if (cursor_c >= 0) cursor_c = COL8_FFFFFF;
				}
				timer_settime(timer3, 50);
				if (cursor_c >= 0) {
					box_fill32(buf_win, 144, cursor_c, cursor_x, 28, cursor_x + 7, 43);
					sheet_refresh(sht_win, cursor_x, 28, cursor_x + 8, 44);
				}
            }
        }
    }

fail:
    for (;;) io_hlt();
}
