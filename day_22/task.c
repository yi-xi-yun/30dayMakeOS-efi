#include "bootpack.h"

struct TASKCTL *taskctl;
struct TIMER *task_timer;

void task_idle(void) {
    for (;;) {
        io_hlt();
    }
}

void task_switchsub(void) {
    for (int i = 0; i < MAX_TASKLEVELS; i++) {
        if (taskctl->level[i].running > 0) {
            taskctl->now_lv = i;
            break;
        }
    }
    taskctl->lv_change = 0;
}

struct TASK *task_init(void) {
    uint64_t p = mem_alloc(sizeof(struct TASKCTL));
    taskctl = (struct TASKCTL *)p;

	memset(taskctl, 0, sizeof(struct TASKCTL));
	
    for (int i = 0; i < MAX_TASKS; i++) {
        taskctl->tasks0[i].flags = TASK_FLAG_FREE;
		taskctl->tasks0[i].sel = (uint16_t)(GDT_TSS_START + 2 * i) * 8;
		memset(&taskctl->tasks0[i].tss, 0, sizeof(struct TSS));
		taskctl->tasks0[i].tss.iomap = 0xffff;
        set_tss_descriptor(taskctl->tasks0[i].sel,
                           (uint64_t)&taskctl->tasks0[i].tss,
                           sizeof(struct TSS) - 1);		
    }
    for (int i = 0; i < MAX_TASKLEVELS; i++) {
        taskctl->level[i].running = 0;
        taskctl->level[i].now = 0;
    }

    struct TASK *task = task_alloc();
    task->flags = TASK_FLAG_RUN;
    task->priority = 2;
    task->level = 1; 
    taskctl->level[1].tasks[0] = task;
    taskctl->level[1].running = 1;
    taskctl->now_lv = 1;

    struct TASK *idle = task_alloc();
    uint64_t stack_phys = mem_alloc(4096);
    uint64_t stack_top = stack_phys + 4096;
    idle->ctx.cr3 = get_cr3();
    idle->ctx.rsp = (stack_top & ~0xfULL) - 8;
    idle->ctx.rip = (uint64_t)task_idle;
    idle->ctx.rflags = 0x202;
    idle->ctx.cs = get_cs();
    idle->ctx.ss = get_ss();
    idle->ctx.fs = get_ss();
    idle->ctx.gs = get_ss();	
    idle->priority = 1;

    idle->level = MAX_TASKLEVELS - 1;

	task_run(idle, MAX_TASKLEVELS - 1, 1);

    task_timer = timer_alloc();
    timer_settime(task_timer, task->priority);

	load_tr(task->sel);
	
    return task;
}

struct TASK *task_alloc(void) {
    for (int i = 0; i < MAX_TASKS; i++) {
        if (taskctl->tasks0[i].flags == TASK_FLAG_FREE) {
            struct TASK *task = &taskctl->tasks0[i];
            task->flags = TASK_FLAG_ALLOC;
            return task;
        }
    }
    return 0;
}

void task_run(struct TASK *task, int level, int priority) {
    if (level < 0) {
        level = task->level; // 不改变原有级别
    }
    if (priority > 0) {
        task->priority = priority;
    }

    if (task->flags == TASK_FLAG_RUN && task->level != level) {
        /* 任务处于运行状态，但要改变级别：先从原级别移除 */
        task_remove(task); 
        /* task_remove 会把 flags 置为 SLEEP，下面的 if 会将其加回新级别 */
    }

    if (task->flags != TASK_FLAG_RUN) {
        /* 唤醒休眠任务 */
        task->level = level;
        task->flags = TASK_FLAG_RUN;
        struct TASKLEVEL *tl = &taskctl->level[level];
        tl->tasks[tl->running] = task;
        tl->running++;
    }
    taskctl->lv_change = 1; // 下次切换时重新评估最高级别
}

void task_switch(void) {
    struct TASKLEVEL *tl = &taskctl->level[taskctl->now_lv];
    struct TASK *next_task, *current_task = tl->tasks[tl->now];

    tl->now++;
    if (tl->now == tl->running) {
        tl->now = 0;
    }

    if (taskctl->lv_change != 0) {
        task_switchsub();
        tl = &taskctl->level[taskctl->now_lv];
    }

    next_task = tl->tasks[tl->now];
    timer_settime(task_timer, next_task->priority);

    if (next_task != current_task) {
		enable_tss(next_task->sel);
		load_tr(next_task->sel);
        switch_context(&next_task->ctx, &current_task->ctx);
    }
}

void task_remove(struct TASK *task) {
    int i;
    struct TASKLEVEL *tl = &taskctl->level[task->level];

    for (i = 0; i < tl->running; i++) {
        if (tl->tasks[i] == task) break;
    }

    tl->running--;
    if (i < tl->now) {
        tl->now--;
    }
    if (tl->now >= tl->running) {
        tl->now = 0;
    }
    task->flags = TASK_FLAG_SLEEP;

    for (; i < tl->running; i++) {
        tl->tasks[i] = tl->tasks[i + 1];
    }
}

void task_sleep(struct TASK *task) {
    struct TASK *now_task;
    if (task->flags == TASK_FLAG_RUN) {
        now_task = taskctl->level[taskctl->now_lv].tasks[taskctl->level[taskctl->now_lv].now];
        task_remove(task); // 清除标记、移除队列
        
        if (task == now_task) {
            /* 如果休眠的是自己，立即切换 */
            task_switchsub();
            now_task = taskctl->level[taskctl->now_lv].tasks[taskctl->level[taskctl->now_lv].now];
            enable_tss(now_task->sel);
			load_tr(now_task->sel);
			switch_context(&now_task->ctx, &task->ctx);
        }
    }
}

struct TASK *task_now(void) {
    struct TASKLEVEL *tl = &taskctl->level[taskctl->now_lv];
    return tl->tasks[tl->now];
}