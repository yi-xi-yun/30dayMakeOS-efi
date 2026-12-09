#include "bootpack.h"

int cons_newline(int cursor_y, struct SHEET *sheet) {
    int x, y;

    if (cursor_y < CONS_PAD_Y + CONS_TXT_H - 16) {
        cursor_y += 16;
    } else {
        for (y = CONS_PAD_Y; y < CONS_PAD_Y + CONS_TXT_H - 16; y++) {
            for (x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
                sheet->buf[x + y * sheet->bxsize] =
                    sheet->buf[x + (y + 16) * sheet->bxsize];
            }
        }
        for (y = CONS_PAD_Y + CONS_TXT_H - 16; y < CONS_PAD_Y + CONS_TXT_H; y++) {
            for (x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
                sheet->buf[x + y * sheet->bxsize] = COL8_000000;
            }
        }
        sheet_refresh(sheet, CONS_PAD_X, CONS_PAD_Y,
                      CONS_PAD_X + CONS_TXT_W, CONS_PAD_Y + CONS_TXT_H);
    }
    return cursor_y;
}

int cmd_dir(struct SHEET *sht, int cursor_y);

int cmd_hlt(struct SHEET *sht, int cursor_y);

void console_task(struct SHEET *sheet, unsigned int memtotal) {
    struct TASK *task = task_now();
    struct TIMER *timer;
    int i, fifobuf[128];
    int cursor_x = CONS_INPUT_X, cursor_y = CONS_PAD_Y;
    int cursor_c = -1;
    char s[30];
    char cmdline[80];

    cmdline[0] = 0;

    fifo32_init(&task->fifo, 128, fifobuf, task);
    timer = timer_alloc();
    timer_init(timer, &task->fifo, 1);
    timer_settime(timer, 50);

    int prompt_end_x = CONS_PAD_X + 8;
	sprintf(s, "%s>", current_path);
	putfonts8_asc_sht(sheet, CONS_PAD_X, CONS_PAD_Y, COL8_FFFFFF, COL8_000000, s, strlen(s));
	prompt_end_x = CONS_PAD_X + strlen(s) * 8;
	cursor_x     = prompt_end_x;

    for (;;) {
        io_cli();
        if (fifo32_status(&task->fifo) == 0) {
            task_sleep(task);
            io_sti();
        } else {
            i = fifo32_get(&task->fifo);
            io_sti();

            if (i <= 1) {
                if (i != 0) {
                    timer_init(timer, &task->fifo, 0);
                    if (cursor_c >= 0) cursor_c = COL8_000000;
                } else {
                    timer_init(timer, &task->fifo, 1);
                    if (cursor_c >= 0) cursor_c = COL8_FFFFFF;
                }
                timer_settime(timer, 50);
            }

            if (i == 2) {
                cursor_c = COL8_FFFFFF;
            }
            if (i == 3) {
                box_fill32(sheet->buf, sheet->bxsize, COL8_000000,
                           cursor_x, cursor_y, cursor_x + 7, cursor_y + 15);
                cursor_c = -1;
            }

            if (256 <= i && i <= 511) {
                if (i == 8 + 256) {      /* 退格 */
                    if (cursor_x > prompt_end_x) {
                        putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                          COL8_FFFFFF, COL8_000000, " ", 1);
                        cursor_x -= 8;
                    }
                } else if (i == 10 + 256) {  /* 回车 */
                    putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                      COL8_FFFFFF, COL8_000000, " ", 1);
                    cmdline[(cursor_x - prompt_end_x) / 8] = 0;
                    cursor_y = cons_newline(cursor_y, sheet);

					/* 命令解析 */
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
                        for (int y = CONS_PAD_Y; y < CONS_PAD_Y + CONS_TXT_H; y++) {
                            for (int x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
                                sheet->buf[x + y * sheet->bxsize] = COL8_000000;
                            }
                        }
                        sheet_refresh(sheet, CONS_PAD_X, CONS_PAD_Y,
                                      CONS_PAD_X + CONS_TXT_W, CONS_PAD_Y + CONS_TXT_H);
                        cursor_y = CONS_PAD_Y;
                    } else if (strcmp(cmdline, "dir") == 0) {
						cursor_y = cmd_dir(sheet, cursor_y);
					} else if (cmdline[0]=='c' && cmdline[1]=='d' && cmdline[2]==' '){
						if (!cmd_change_dir(cmdline + 3)) {
							putfonts8_asc_sht(sheet, CONS_PAD_X, cursor_y,
											  COL8_FFFFFF, COL8_000000,
											  "The system cannot find the path specified.", 42);
							cursor_y = cons_newline(cursor_y, sheet);
						}
					} else if (cmdline[0]=='t' && cmdline[1]=='y' && cmdline[2]=='p' && cmdline[3]=='e' && cmdline[4]==' '){
						cursor_y = cmd_type(sheet, cursor_y, cmdline + 5);
					}
					
					else if (cmdline[0] != 0) {
                        cursor_y = cmd_app(sheet, cursor_y, cmdline);
                    }

					sprintf(s, "%s>", current_path);
					putfonts8_asc_sht(sheet, CONS_PAD_X, cursor_y, COL8_FFFFFF, COL8_000000, s, strlen(s));
					prompt_end_x = CONS_PAD_X + strlen(s) * 8;
					cursor_x     = prompt_end_x;
					cmdline[0]   = 0;
                } else {
                    if (cursor_x < CONS_PAD_X + CONS_TXT_W) {
                        s[0] = i - 256;
                        s[1] = 0;
                        cmdline[(cursor_x - prompt_end_x) / 8] = i - 256;
                        putfonts8_asc_sht(sheet, cursor_x, cursor_y,
                                          COL8_FFFFFF, COL8_000000, s, 1);
                        cursor_x += 8;
                    }
                }
            }

            if (cursor_c >= 0) {
                box_fill32(sheet->buf, sheet->bxsize, cursor_c,
                           cursor_x, cursor_y, cursor_x + 7, cursor_y + 15);
            }
            sheet_refresh(sheet, cursor_x, cursor_y, cursor_x + 8, cursor_y + 16);
        }
    }
}

