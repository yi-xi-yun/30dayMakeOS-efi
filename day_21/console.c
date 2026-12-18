#include "bootpack.h"

void cons_newline(struct CONSOLE *cons) {
    int x, y;
    struct SHEET *sheet = cons->sht;

    if (cons->cur_y < CONS_PAD_Y + CONS_TXT_H - 16) {
        cons->cur_y += 16;
    } else {
        for (y = CONS_PAD_Y; y < CONS_PAD_Y + CONS_TXT_H - 16; y++) {
            for (x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
                sheet->buf[x + y * sheet->bxsize] = sheet->buf[x + (y + 16) * sheet->bxsize];
            }
        }
        for (y = CONS_PAD_Y + CONS_TXT_H - 16; y < CONS_PAD_Y + CONS_TXT_H; y++) {
            for (x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
                sheet->buf[x + y * sheet->bxsize] = COL8_000000;
            }
        }
        sheet_refresh(sheet, CONS_PAD_X, CONS_PAD_Y, CONS_PAD_X + CONS_TXT_W, CONS_PAD_Y + CONS_TXT_H);
    }
    cons->cur_x = CONS_PAD_X;
}

void cons_putchar(struct CONSOLE *cons, int chr, char move) {
    char s[2];
    s[0] = chr;
    s[1] = 0;

    if (s[0] == 0x09) {
		/* Tab */
        for (;;) {
            putfonts8_asc_sht(cons->sht, cons->cur_x, cons->cur_y, COL8_FFFFFF, COL8_000000, " ", 1);
            cons->cur_x += 8;
            if (cons->cur_x >= CONS_PAD_X + CONS_TXT_W) {
                cons_newline(cons);
            }
            if (((cons->cur_x - CONS_PAD_X) & 0x1F) == 0) break;
        }
    } else if (s[0] == 0x0a) {
		/* 换行 */
        cons_newline(cons);
    } else if (s[0] == 0x0d) {
		/* 回车（忽略）*/
    } else {
		/* 一般字符 */
        putfonts8_asc_sht(cons->sht, cons->cur_x, cons->cur_y, COL8_FFFFFF, COL8_000000, s, 1);
        if (move != 0) {
            cons->cur_x += 8;
            if (cons->cur_x >= CONS_PAD_X + CONS_TXT_W) {
                cons_newline(cons);
            }
        }
    }
}

void cons_putstr(struct CONSOLE *cons, const char *s) {
    for (; *s != 0; s++) {
        cons_putchar(cons, *s, 1);
    }
}

extern int g_memtotal;

void cmd_mem(struct CONSOLE *cons) {
    char s[64];
    sprintf(s, "total %dMB\n", g_memtotal / (1024 * 1024));
    cons_putstr(cons, s);
    sprintf(s, "free  %dMB\n\n", (int)(mem_total() / (1024 * 1024)));
    cons_putstr(cons, s);
}

void cmd_cls(struct CONSOLE *cons) {
    int x, y;
    struct SHEET *sheet = cons->sht;
    for (y = CONS_PAD_Y; y < CONS_PAD_Y + CONS_TXT_H; y++) {
        for (x = CONS_PAD_X; x < CONS_PAD_X + CONS_TXT_W; x++) {
            sheet->buf[x + y * sheet->bxsize] = COL8_000000;
        }
    }
    sheet_refresh(sheet, CONS_PAD_X, CONS_PAD_Y, CONS_PAD_X + CONS_TXT_W, CONS_PAD_Y + CONS_TXT_H);
    cons->cur_x = CONS_PAD_X;
    cons->cur_y = CONS_PAD_Y;
}

void cmd_type(struct CONSOLE *cons, const char *filename) {
    struct FAT_DIRENT *entry = fat_find_entry(cons->current_dir_cluster, filename);
    
    if (!entry || (entry->attr & FAT_ATTR_DIRECTORY)) {
        cons_putstr(cons, "The system cannot find the file specified.\n\n");
		cons->ret_val=1;
        return;
    }
    if (entry->file_size == 0) return;

    uint8_t *buf = (uint8_t *)mem_alloc(entry->file_size);
    
    fat_load_file(entry, buf);
    for (uint32_t i = 0; i < entry->file_size; i++) {
        cons_putchar(cons, buf[i], 1);
    }
    mem_free((uint64_t)buf, entry->file_size);
    cons_newline(cons);
	cons->ret_val=0;
	return;
}

void cmd_app(struct CONSOLE *cons, const char *filename) {
    struct FAT_DIRENT *entry = fat_find_entry(cons->current_dir_cluster, filename);
	
    char s[100];
	if (!entry || (entry->attr & FAT_ATTR_DIRECTORY)) {
		strcpy(s, filename);
		char *p = s;
		for(; *p != 0x00; p++);
		p[0] = '.';
		p[1] = 'e';
		p[2] = 'x';
		p[3] = 'e';
		p[4] = 0x00;
		entry = fat_find_entry(cons->current_dir_cluster, s);
	}
    if (!entry || (entry->attr & FAT_ATTR_DIRECTORY)) {
		sprintf(s, "\'%s\' is not recognized as an internal or external command, \n"
		"operable program or batch file. \n\n", filename);
        cons_putstr(cons, s);
        return;
    }
    if (entry->file_size == 0) return;

    uint8_t *buf = (uint8_t *)mem_alloc(entry->file_size);
    fat_load_file(entry, buf);
	
    uint64_t entry_point = load_pe(buf, entry->file_size);
    if (entry_point != 0) {
        //cons->ret_val = ((int (*)())entry_point)();
		uint64_t p = mem_alloc(4096);
		uint64_t q = 0x7ffffffff000ULL;
		map_page_4k_user(q, p);
		start_app(entry_point, q + 4096 - 8, &task_now()->tss.rsp0);
    } else {
        cons_putstr(cons, "PE file format error. \n");
		cons->ret_val=1;
    }

    cons_newline(cons);
	mem_free(buf, entry->file_size);
	return;

}

void cons_runcmd(char *cmdline, struct CONSOLE *cons) {
    if (strcmp(cmdline, "mem") == 0) {
        cmd_mem(cons);
		cons->ret_val=0;
    } else if (strcmp(cmdline, "cls") == 0) {
        cmd_cls(cons);
		cons->ret_val=0;
    } else if (strcmp(cmdline, "dir") == 0) {
        cmd_dir(cons);
		cons->ret_val=0;
    } else if (strncmp(cmdline, "cd ", 3) == 0) {
        if (!cmd_change_dir(cons, cmdline + 3)) {
            cons_putstr(cons, "The system cannot find the path specified.\n");
			cons->ret_val=1;
        } else {
			cons->ret_val=0;
		}
		cons_newline(cons);
    } else if (strncmp(cmdline, "type ", 5) == 0) {
        cmd_type(cons, cmdline + 5);
    } else if (strcmp(cmdline, "$?") == 0){
		char s[10];
		sprintf(s, "%d\n", cons->ret_val);
		cons_putstr(cons, s);
	} else if (cmdline[0] != 0) {
        cmd_app(cons, cmdline);
    }
}

void console_task(struct SHEET *sheet) {
    struct TIMER *timer;
    struct TASK *task = task_now();
	
    int i, fifobuf[128];
    struct CONSOLE cons;
    char cmdline[256];
    char s[300];
    int cmd_idx = 0;

    cons.sht = sheet;
    cons.cur_x = CONS_PAD_X;
    cons.cur_y = CONS_PAD_Y;
    cons.cur_c = -1;
    cons.current_dir_cluster = 0;
	cons.ret_val = 0;
    strcpy(cons.current_path, "\\");

    fifo32_init(&task->fifo, 128, fifobuf, task);
    timer = timer_alloc();
    timer_init(timer, &task->fifo, 1);
    timer_settime(timer, 50);

    sprintf(s, "A:%s>", cons.current_path);
    cons_putstr(&cons, s);
    int prompt_end_x = cons.cur_x;

	task->cons=&cons;
	
    for (;;) {
        io_cli();
        if (fifo32_status(&task->fifo) == 0) {
            task_sleep(task);
            io_sti();
        } else {
            i = fifo32_get(&task->fifo);
            io_sti();

            if (i <= 1) { /* 光标定时器 */
                if (i != 0) {
                    timer_init(timer, &task->fifo, 0);
                    if (cons.cur_c >= 0) cons.cur_c = COL8_000000;
                } else {
                    timer_init(timer, &task->fifo, 1);
                    if (cons.cur_c >= 0) cons.cur_c = COL8_FFFFFF;
                }
                timer_settime(timer, 50);
            }

            if (i == 2)   /* 光标 ON */
				cons.cur_c = COL8_FFFFFF; 
			
            if (i == 3) { /* 光标 OFF */
                box_fill32(sheet->buf, sheet->bxsize, COL8_000000, cons.cur_x, cons.cur_y, cons.cur_x + 7, cons.cur_y + 15);
                cons.cur_c = -1;
            }

            if (256 <= i && i <= 511) { /* 键盘数据 */
                if (i == 8 + 256) {
					/* 退格 */
                    if (cons.cur_x > prompt_end_x) {
                        cons_putchar(&cons, ' ', 0);
                        cons.cur_x -= 8;
                        cmd_idx--;
                    }
                } else if (i == 10 + 256) {
					/* 回车 */
                    cons_putchar(&cons, ' ', 0);
                    cmdline[cmd_idx] = 0;
                    cons_newline(&cons);
                    
                    cons_runcmd(cmdline, &cons);

                    sprintf(s, "A:%s>", cons.current_path);
                    cons_putstr(&cons, s);
                    prompt_end_x = cons.cur_x;
                    cmd_idx = 0;
                } else { 
					/* 一般字符 */
                    if (cons.cur_x < CONS_PAD_X + CONS_TXT_W - 8) {
                        cmdline[cmd_idx++] = i - 256;
                        cons_putchar(&cons, i - 256, 1);
                    }
                }
            }

            /* 刷新光标 */
            if (cons.cur_c >= 0) {
                box_fill32(sheet->buf, sheet->bxsize, cons.cur_c, cons.cur_x, cons.cur_y, cons.cur_x + 7, cons.cur_y + 15);
            }
            sheet_refresh(sheet, cons.cur_x, cons.cur_y, cons.cur_x + 8, cons.cur_y + 16);
        }
    }
}

uint64_t inthandler40_sub(uint64_t rcx, uint64_t rdx, uint64_t r8, uint64_t r9,
	uint64_t r15, uint64_t r14, uint64_t r13, uint64_t r12, uint64_t r11, uint64_t r10,
	uint64_t rbp, uint64_t rdi, uint64_t rsi, uint64_t rbx, uint64_t rax){
	
	struct TASK *task=task_now();
	struct CONSOLE *cons=task->cons;

	if (rdx == 1){
		cons_putchar(cons, rax & 0xff, 1);
	}
	else if (rdx == 2){
		cons_putstr(cons, (char *)rax);
	}
	else if (rdx == 4){
		task->cons->ret_val = rax;
		return (uint64_t)&task->tss.rsp0;
	}
	return 0;
}

uint64_t inthandler0d_sub(uint16_t *rsp){
	struct TASK *task=task_now();
	struct CONSOLE *cons=task->cons;
	cons_putstr(cons, "\nINT 0D:\n\tGeneral Protected Exception.\n");
	task->cons->ret_val=-1;
	return (uint64_t)&task->tss.rsp0;
}