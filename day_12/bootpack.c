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

void putfonts8_asc_sht(struct SHEET *sht, int x, int y,
                       uint32_t color, uint32_t back, const char *s, int l) {
    box_fill32(sht->buf, sht->bxsize, back, x, y, x + l * 8 - 1, y + 15);
    put_fonts32_asc(sht->buf, sht->bxsize, x, y, color, s);
    sheet_refresh(sht, x, y, x + l * 8, y + 16);
}


void kernel_main(BOOT_INFO *boot_info) {
    if (boot_info->magic != BOOT_INFO_MAGIC) goto fail;
    g_bootinfo = boot_info;

    uint32_t *vram = (uint32_t *)boot_info->fb_base;
    int xsize = boot_info->hres;
    int ysize = boot_info->vres;
    int ppsl  = boot_info->ppsl;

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

    int mx = (xsize - 16) / 2;
    int my = (ysize - 28 - 16) / 2;

    sheet_slide(sht_back,  0,  0);
    sheet_slide(sht_win,   80, 72);
    sheet_slide(sht_mouse, mx, my);
    sheet_updown(sht_back,  0);
    sheet_updown(sht_win,   1);
    sheet_updown(sht_mouse, 2);


    init_idt();
    init_pit();

    io_out8(PIC0_IMR, 0xf8);
    io_out8(PIC1_IMR, 0xef);

    /*FIFO32*/
    static struct FIFO32 fifo;
    static int fifobuf[128];
    fifo32_init(&fifo, 128, fifobuf);

    init_keyboard(&fifo, 256);

    static struct MOUSE_DEC mdec;
    enable_mouse(&fifo, 512, &mdec);

    /*定时器*/
    struct TIMER *timer  = timer_alloc(); timer_init(timer,  &fifo, 10); timer_settime(timer,  1000);
    struct TIMER *timer2 = timer_alloc(); timer_init(timer2, &fifo, 3);  timer_settime(timer2, 300);
    struct TIMER *timer3 = timer_alloc(); timer_init(timer3, &fifo, 1);  timer_settime(timer3, 50);

    /*初始文本*/
    char s[40];

    sprintf(s, "%3d, %3d", mx, my);
    putfonts8_asc_sht(sht_back, 0, 0, COL8_FFFFFF, COL8_008484, s, 10);

    sprintf(s, "mem: %d MB free",
            (int)(mem_total() / (1024ULL * 1024ULL)));
    putfonts8_asc_sht(sht_back, 0, 32, COL8_FFFFFF, COL8_008484, s, 18);

    unsigned int last_count = 0;

    for (;;) {
        if (timerctl.count != last_count) {
            last_count = timerctl.count;
            sprintf(s, "%010d", timerctl.count);
            putfonts8_asc_sht(sht_win, 40, 28, COL8_000000, COL8_C6C6C6, s, 10);
        }

        io_cli();
        if (fifo32_status(&fifo) == 0) {
            io_stihlt();
        } else {
            int i = fifo32_get(&fifo);
            io_sti();

            if (256 <= i && i <= 511) {           /* 键盘 */
                sprintf(s, "%02X", i - 256);
                putfonts8_asc_sht(sht_back, 0, 16, COL8_FFFFFF, COL8_008484, s, 2);
            } else if (512 <= i && i <= 767) {    /* 鼠标 */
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
                    sheet_slide(sht_mouse, mx, my);
                }
            } else if (i == 10) {                  /* 10秒定时器 */
                putfonts8_asc_sht(sht_back, 0, 64,
                                  COL8_FFFFFF, COL8_008484, "10[sec]", 7);
            } else if (i == 3) {                   /* 3秒定时器 */
                putfonts8_asc_sht(sht_back, 0, 80,
                                  COL8_FFFFFF, COL8_008484, "3[sec]", 6);
            } else if (i == 1) {                   /* 光标闪烁：亮 */
                timer_init(timer3, &fifo, 0);
                box_fill32(buf_back, xsize, COL8_FFFFFF, 8, 96, 15, 111);
                timer_settime(timer3, 50);
                sheet_refresh(sht_back, 8, 96, 16, 112);
            } else if (i == 0) {                   /* 光标闪烁：灭 */
                timer_init(timer3, &fifo, 1);
                box_fill32(buf_back, xsize, COL8_008484, 8, 96, 15, 111);
                timer_settime(timer3, 50);
                sheet_refresh(sht_back, 8, 96, 16, 112);
            }
        }
    }

fail:
    for (;;) io_hlt();
}
