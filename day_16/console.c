#include "bootpack.h"

int cons_newline(int cursor_y, struct SHEET *sheet) {
    int x, y;

    if (cursor_y < 28 + 112) {
        cursor_y += 16;
    } else {
        for (y = 28; y < 28 + 112; y++) {
            for (x = 8; x < 8 + 240; x++) {
                sheet->buf[x + y * sheet->bxsize] =
                    sheet->buf[x + (y + 16) * sheet->bxsize];
            }
        }
        for (y = 28 + 112; y < 28 + 128; y++) {
            for (x = 8; x < 8 + 240; x++) {
                sheet->buf[x + y * sheet->bxsize] = COL8_000000;
            }
        }
        sheet_refresh(sheet, 8, 28, 8 + 240, 28 + 128);
    }
    return cursor_y;
}

void console_task(struct SHEET *sheet, unsigned int memtotal) {
    struct TASK *task = task_now();
    struct TIMER *timer;
    int i, fifobuf[128];
    int cursor_x = 16, cursor_y = 28;
    int cursor_c = -1;                   /* -1光标隐藏 */
    char s[30], cmdline[30];

    fifo32_init(&task->fifo, 128, fifobuf, task);
    timer = timer_alloc();
    timer_init(timer, &task->fifo, 1);
    timer_settime(timer, 50);

    /* 显示提示符 */
    putfonts8_asc_sht(sheet, 8, 28, COL8_FFFFFF, COL8_000000, ">", 1);

    for (;;) {
        io_cli();
        if (fifo32_status(&task->fifo) == 0) {
            task_sleep(task);
            io_sti();
        } else {
            i = fifo32_get(&task->fifo);
            io_sti();

            if (i <= 1) {                /* 光标闪烁定时器 */
                if (i != 0) {
                    timer_init(timer, &task->fifo, 0);
                    if (cursor_c >= 0) cursor_c = COL8_000000;
                } else {
                    timer_init(timer, &task->fifo, 1);
                    if (cursor_c >= 0) cursor_c = COL8_FFFFFF;
                }
                timer_settime(timer, 50);
            }

            if (i == 2) {                /* 光标 ON */
                cursor_c = COL8_FFFFFF;
            }
            if (i == 3) {                /* 光标 OFF */
                box_fill32(sheet->buf, sheet->bxsize, COL8_000000,
                           cursor_x, cursor_y, cursor_x + 7, cursor_y + 15);
                cursor_c = -1;
            }

            if (256 <= i && i <= 511) {  /* 键盘数据 */
                if (i == 8 + 256) {      /* 退格 */
                    if (cursor_x > 16) {
                        putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                          COL8_FFFFFF, COL8_000000, " ", 1);
                        cursor_x -= 8;
                    }
                } else if (i == 10 + 256) {  /* 回车 */
                    /* 擦除光标 */
                    putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                      COL8_FFFFFF, COL8_000000, " ", 1);
                    cmdline[cursor_x / 8 - 2] = 0;
                    cursor_y = cons_newline(cursor_y, sheet);

                    if (strcmp(cmdline, "mem") == 0) {
                        sprintf(s, "total %dMB", memtotal / (1024 * 1024));
                        putfonts8_asc_sht(sheet, 8, cursor_y,
                                          COL8_FFFFFF, COL8_000000, s, 30);
                        cursor_y = cons_newline(cursor_y, sheet);

                        sprintf(s, "free  %dMB", (int)(mem_total() / 1024 / 1024));
                        putfonts8_asc_sht(sheet, 8, cursor_y,
                                          COL8_FFFFFF, COL8_000000, s, 30);
                        cursor_y = cons_newline(cursor_y, sheet);
                        cursor_y = cons_newline(cursor_y, sheet);
                    } else if (strcmp(cmdline, "cls") == 0) {
                        for (int y = 28; y < 28 + 128; y++) {
                            for (int x = 8; x < 8 + 240; x++) {
                                sheet->buf[x + y * sheet->bxsize] = COL8_000000;
                            }
                        }
                        sheet_refresh(sheet, 8, 28, 8 + 240, 28 + 128);
                        cursor_y = 28;
                    } else if (cmdline[0] != 0) {
                        putfonts8_asc_sht(sheet, 8, cursor_y,
                                          COL8_FFFFFF, COL8_000000,
                                          "Bad command.", 12);
                        cursor_y = cons_newline(cursor_y, sheet);
                        cursor_y = cons_newline(cursor_y, sheet);
                    }

                    /* 显示新提示符 */
                    putfonts8_asc_sht(sheet, 8, cursor_y,
                                      COL8_FFFFFF, COL8_000000, ">", 1);
                    cursor_x = 16;
                } else {
                    if (cursor_x < 240) {   /* 一般字符 */
                        s[0] = i - 256;
                        s[1] = 0;
                        cmdline[cursor_x / 8 - 2] = i - 256;
                        putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                          COL8_FFFFFF, COL8_000000, s, 1);
                        cursor_x += 8;
                    }
                }
            }

            /* 重新显示光标 */
            if (cursor_c >= 0) {
                box_fill32(sheet->buf, sheet->bxsize, cursor_c,
                           cursor_x, cursor_y, cursor_x + 7, cursor_y + 15);
            }
            sheet_refresh(sheet, cursor_x, cursor_y, cursor_x + 8, cursor_y + 16);
        }
    }
}