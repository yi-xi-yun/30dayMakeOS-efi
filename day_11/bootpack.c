#include "bootpack.h"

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

BOOT_INFO *g_bootinfo;
struct FIFO8 keyfifo, mousefifo;

//等待键盘控制电路准备完毕
void wait_KBC_sendready(void) {
    for (;;) {
        if ((io_in8(PORT_KEYSTA) & KEYSTA_SEND_NOTREADY) == 0) {
            break;
        }
    }
}

//初始化键盘控制电路（同时激活鼠标电路）
void init_keyboard(void) {
    wait_KBC_sendready();
    io_out8(PORT_KEYCMD, KEYCMD_WRITE_MODE);
    wait_KBC_sendready();
    io_out8(PORT_KEYDAT, KBC_MODE);
}

// 激活鼠标本身
void enable_mouse(void) {
    wait_KBC_sendready();
    io_out8(PORT_KEYCMD, KEYCMD_SENDTO_MOUSE);
    wait_KBC_sendready();
    io_out8(PORT_KEYDAT, MOUSECMD_ENABLE);     //0xF4是激活鼠标指令，鼠标收到后会回0xFA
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

void make_window8(uint32_t *buf, int xsize, int ysize, const char *title) {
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

    /* 标题栏 */
    box_fill32(buf, xsize, COL8_000084, 2, 2, xsize - 3, 19);
    put_fonts32_asc(buf, xsize, 24, 4, COL8_FFFFFF, title);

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


void kernel_main(BOOT_INFO *boot_info) {
    if (boot_info->magic != BOOT_INFO_MAGIC) {
        goto fail;
    }

    g_bootinfo = boot_info;

    uint32_t *vram = (uint32_t *)boot_info->fb_base;
    int xsize = boot_info->hres;
    int ysize = boot_info->vres;
    int ppsl  = boot_info->ppsl;

	/*内存管理初始化*/
    mem_init();

    /*图层*/
    struct SHTCTL *shtctl = shtctl_init(vram, xsize, ysize, ppsl);
    if (shtctl == 0) goto fail;

    struct SHEET *sht_back  = sheet_alloc(shtctl);
    struct SHEET *sht_win   = sheet_alloc(shtctl);
    struct SHEET *sht_mouse = sheet_alloc(shtctl);
    if (!sht_back || !sht_win || !sht_mouse) goto fail;

    uint64_t back_phys  = mem_alloc((uint64_t)xsize * ysize * 4);
    uint64_t win_phys   = mem_alloc(160ULL * 52 * 4);
    uint64_t mouse_phys = mem_alloc(16ULL * 16 * 4);
    if (!back_phys || !win_phys || !mouse_phys) goto fail;

    uint32_t *buf_back  = (uint32_t *)back_phys;
    uint32_t *buf_win   = (uint32_t *)win_phys;
    uint32_t *buf_mouse = (uint32_t *)mouse_phys;

    sheet_setbuf(sht_back,  buf_back,  xsize, ysize, SHEET_COL_INV);
    sheet_setbuf(sht_win,   buf_win,   160,   52,    SHEET_COL_INV);
    sheet_setbuf(sht_mouse, buf_mouse, 16,    16,    SHEET_COL_INV);

    init_screen(buf_back, xsize, xsize, ysize);
    init_mouse_cursor32(buf_mouse, SHEET_COL_INV);
    make_window8(buf_win, 160, 52, "counter");

    char s[40];

    int mx = (xsize - 16) / 2;
    int my = (ysize - 28 - 16) / 2;
    sprintf(s, "%3d, %3d", mx, my);
    put_fonts32_asc(buf_back, xsize, 0, 0, COL8_FFFFFF, s);

    sprintf(s, "mem: %d MB free",
            (int)(mem_total() / (1024ULL * 1024ULL)));
    put_fonts32_asc(buf_back, xsize, 0, 48, COL8_FFFFFF, s);

    /*图层排序*/
    sheet_slide(sht_back,  0,  0);
    sheet_slide(sht_win,   80, 72);
    sheet_slide(sht_mouse, mx, my);
    sheet_updown(sht_back,  0);
    sheet_updown(sht_win,   1);
    sheet_updown(sht_mouse, 2);

    /*键盘/鼠标中断的初始化*/
    static unsigned char keybuf[32];
    static unsigned char mousebuf[128];
    fifo8_init(&keyfifo,   32,  keybuf);
    fifo8_init(&mousefifo, 128, mousebuf);

    init_idt();
	
	/*定时器*/
	init_pit();
	static unsigned char timerbuf[8], timerbuf2[8], timerbuf3[8];
    struct FIFO8 timerfifo, timerfifo2, timerfifo3;

    fifo8_init(&timerfifo, 8, timerbuf);
    struct TIMER *timer = timer_alloc();
    timer_init(timer, &timerfifo, 1);
    timer_settime(timer, 1000);          /* 10秒 */

    fifo8_init(&timerfifo2, 8, timerbuf2);
    struct TIMER *timer2 = timer_alloc();
    timer_init(timer2, &timerfifo2, 1);
    timer_settime(timer2, 300);          /* 3秒 */

    fifo8_init(&timerfifo3, 8, timerbuf3);
    struct TIMER *timer3 = timer_alloc();
    timer_init(timer3, &timerfifo3, 1);
    timer_settime(timer3, 50);           /* 0.5秒,闪烁用 */
	
    io_out8(PIC0_IMR, 0xf8);  /*IRQ0+IRQ1+IRQ2*/
    io_out8(PIC1_IMR, 0xef);
    init_keyboard();
    enable_mouse();

    unsigned char i;
    struct MOUSE_DEC mdec={0};
    unsigned int count=0, last_count=0;
	

    for (;;) {
        if (timerctl.count != last_count) {
            last_count = timerctl.count;
            sprintf(s, "%010d", timerctl.count);
            box_fill32(buf_win, 160, COL8_C6C6C6, 40, 28, 119, 43);
            put_fonts32_asc(buf_win, 160, 40, 28, COL8_000000, s);
            sheet_refresh(sht_win, 40, 28, 120, 44);
        }

        io_cli();
        if (fifo8_status(&keyfifo) + fifo8_status(&mousefifo)
            + fifo8_status(&timerfifo) + fifo8_status(&timerfifo2)
            + fifo8_status(&timerfifo3) == 0) {
            io_stihlt();
        } else {
            if (fifo8_status(&keyfifo) != 0) {
                i = fifo8_get(&keyfifo);
                io_sti();
                sprintf(s, "%02X", i);
                box_fill32(buf_back, xsize, COL8_008484, 0, 16, 15, 31);
                put_fonts32_asc(buf_back, xsize, 0, 16, COL8_FFFFFF, s);
                sheet_refresh(sht_back, 0, 16, 16, 32);
            } else if (fifo8_status(&mousefifo) != 0) {
                i = fifo8_get(&mousefifo);
                io_sti();
                if (mouse_decode(&mdec, i) != 0) {
                    sprintf(s, "[lcr %4d %4d]", mdec.x, mdec.y);
                    if (mdec.btn & 0x01) s[1] = 'L';
                    if (mdec.btn & 0x02) s[3] = 'R';
                    if (mdec.btn & 0x04) s[2] = 'C';
                    box_fill32(buf_back, xsize, COL8_008484,
                               32, 16, 32 + 15 * 8 - 1, 31);
                    put_fonts32_asc(buf_back, xsize, 32, 16, COL8_FFFFFF, s);
                    sheet_refresh(sht_back, 32, 16, 32 + 15 * 8, 32);

                    mx += mdec.x;
                    my += mdec.y;
                    if (mx < 0)         mx = 0;
                    if (my < 0)         my = 0;
                    if (mx > xsize - 1) mx = xsize - 1;
                    if (my > ysize - 1) my = ysize - 1;

                    sprintf(s, "%3d, %3d", mx, my);
                    box_fill32(buf_back, xsize, COL8_008484, 0, 0, 79, 15);
                    put_fonts32_asc(buf_back, xsize, 0, 0, COL8_FFFFFF, s);
                    sheet_refresh(sht_back, 0, 0, 80, 16);

                    sheet_slide(sht_mouse, mx, my);
                }
            } else if (fifo8_status(&timerfifo) != 0) {
                i = fifo8_get(&timerfifo);
                io_sti();
                put_fonts32_asc(buf_back, xsize, 0, 64, COL8_FFFFFF, "10[sec]");
                sheet_refresh(sht_back, 0, 64, 56, 80);
            } else if (fifo8_status(&timerfifo2) != 0) {
                i = fifo8_get(&timerfifo2);
                io_sti();
                put_fonts32_asc(buf_back, xsize, 0, 80, COL8_FFFFFF, "3[sec]");
                sheet_refresh(sht_back, 0, 80, 48, 96);
            } else if (fifo8_status(&timerfifo3) != 0) {
                i = fifo8_get(&timerfifo3);
                io_sti();
                if (i != 0) {
                    timer_init(timer3, &timerfifo3, 0);
                    box_fill32(buf_back, xsize, COL8_FFFFFF, 8, 96, 15, 111);
                } else {
                    timer_init(timer3, &timerfifo3, 1);
                    box_fill32(buf_back, xsize, COL8_008484, 8, 96, 15, 111);
                }
                timer_settime(timer3, 50);
                sheet_refresh(sht_back, 0, 96, 16, 112);
            }
        }
    }

fail:
    for (;;) {
        io_hlt();
    }
}