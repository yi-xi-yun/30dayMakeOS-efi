#include "bootpack.h"

struct SHTCTL *shtctl_init(uint32_t *vram, int xsize, int ysize, int ppsl) {
    uint64_t p = mem_alloc(sizeof(struct SHTCTL));
    if (p == 0)
        return 0;

    uint64_t m = mem_alloc((uint64_t)xsize * ysize);
    if (m == 0) {
        mem_free(p, sizeof(struct SHTCTL));
        return 0;
    }

    struct SHTCTL *ctl = (struct SHTCTL *)p;
    ctl->vram  = vram;
    ctl->map   = (unsigned char *)m;
    ctl->xsize = xsize;
    ctl->ysize = ysize;
    ctl->ppsl  = ppsl;
    ctl->top   = -1;
    for (int i = 0; i < MAX_SHEETS; i++) {
        ctl->sheets0[i].flags = 0;
        ctl->sheets0[i].ctl   = ctl;
    }
    return ctl;
}

struct SHEET *sheet_alloc(struct SHTCTL *ctl) {
    for (int i = 0; i < MAX_SHEETS; i++) {
        if (ctl->sheets0[i].flags == 0) {
            struct SHEET *sht = &ctl->sheets0[i];
            sht->flags  = SHEET_USE;
            sht->height = -1;
            return sht;
        }
    }
    return 0;
}

void sheet_setbuf(struct SHEET *sht, uint32_t *buf,
                  int xsize, int ysize, uint32_t col_inv) {
    sht->buf     = buf;
    sht->bxsize  = xsize;
    sht->bysize  = ysize;
    sht->col_inv = col_inv;
}

//map：从h0层到最上层，把每个非透明像素的所属sid写进map
static void sheet_refreshmap(struct SHTCTL *ctl,
                             int vx0, int vy0, int vx1, int vy1, int h0) {
    if (vx0 < 0)          vx0 = 0;
    if (vy0 < 0)          vy0 = 0;
    if (vx1 > ctl->xsize) vx1 = ctl->xsize;
    if (vy1 > ctl->ysize) vy1 = ctl->ysize;

    unsigned char *map = ctl->map;

    for (int h = h0; h <= ctl->top; h++) {
        struct SHEET *sht = ctl->sheets[h];
        unsigned char sid = (unsigned char)(sht - ctl->sheets0);
        uint32_t *buf = sht->buf;

        int bx0 = vx0 - sht->vx0;
        int by0 = vy0 - sht->vy0;
        int bx1 = vx1 - sht->vx0;
        int by1 = vy1 - sht->vy0;

        if (bx0 < 0)           bx0 = 0;
        if (by0 < 0)           by0 = 0;
        if (bx1 > sht->bxsize) bx1 = sht->bxsize;
        if (by1 > sht->bysize) by1 = sht->bysize;

        for (int by = by0; by < by1; by++) {
            int vy = sht->vy0 + by;
            for (int bx = bx0; bx < bx1; bx++) {
                int vx = sht->vx0 + bx;
                if (buf[by * sht->bxsize + bx] != sht->col_inv) {
                    map[vy * ctl->xsize + vx] = sid;
                }
            }
        }
    }
}

//08g+08h 对着map做刷新以消除闪烁
static void sheet_refreshsub(struct SHTCTL *ctl,
                             int vx0, int vy0, int vx1, int vy1,
                             int h0, int h1) {
    if (vx0 < 0)          vx0 = 0;
    if (vy0 < 0)          vy0 = 0;
    if (vx1 > ctl->xsize) vx1 = ctl->xsize;
    if (vy1 > ctl->ysize) vy1 = ctl->ysize;

    uint32_t *vram = ctl->vram;
    unsigned char *map = ctl->map;

    for (int h = h0; h <= h1; h++) {
        struct SHEET *sht = ctl->sheets[h];
        unsigned char sid = (unsigned char)(sht - ctl->sheets0);
        uint32_t *buf = sht->buf;

        int bx0 = vx0 - sht->vx0;
        int by0 = vy0 - sht->vy0;
        int bx1 = vx1 - sht->vx0;
        int by1 = vy1 - sht->vy0;

        if (bx0 < 0)           bx0 = 0;
        if (by0 < 0)           by0 = 0;
        if (bx1 > sht->bxsize) bx1 = sht->bxsize;
        if (by1 > sht->bysize) by1 = sht->bysize;

        for (int by = by0; by < by1; by++) {
            int vy = sht->vy0 + by;
            for (int bx = bx0; bx < bx1; bx++) {
                int vx = sht->vx0 + bx;
                if (map[vy * ctl->xsize + vx] == sid) {
                    vram[vy * ctl->ppsl + vx] = buf[by * sht->bxsize + bx];
                }
            }
        }
    }
}

void sheet_updown(struct SHEET *sht, int height) {
    struct SHTCTL *ctl = sht->ctl;
    int h, old = sht->height;

    if (height > ctl->top + 1) height = ctl->top + 1;
    if (height < -1)           height = -1;
    sht->height = height;

    if (old > height) {
        if (height >= 0) {
            /* 原[height, old-1]的层上移一层到[height+1, old]，
             * sht占据 height。重做height+1..old的map（sht自己的像素在map中的sid 不变，所以从height+1开始即可），
             * 只重画height+1..old（原来被sht遮挡的部分露出来） */
            for (h = old; h > height; h--) {
                ctl->sheets[h] = ctl->sheets[h - 1];
                ctl->sheets[h]->height = h;
            }
            ctl->sheets[height] = sht;

            sheet_refreshmap(ctl, sht->vx0, sht->vy0,
                                  sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                                  height + 1);
            sheet_refreshsub(ctl, sht->vx0, sht->vy0,
                                  sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                                  height + 1, old);
        } else {
            if (ctl->top > old) {
                for (h = old; h < ctl->top; h++) {
                    ctl->sheets[h] = ctl->sheets[h + 1];
                    ctl->sheets[h]->height = h;
                }
            }
            ctl->top--;

            sheet_refreshmap(ctl, sht->vx0, sht->vy0,
                                  sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                                  0);
            sheet_refreshsub(ctl, sht->vx0, sht->vy0,
                                  sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                                  0, old - 1);
        }
    } else if (old < height) {
        if (old >= 0) {
            for (h = old; h < height; h++) {
                ctl->sheets[h] = ctl->sheets[h + 1];
                ctl->sheets[h]->height = h;
            }
            ctl->sheets[height] = sht;
        } else {
            for (h = ctl->top; h >= height; h--) {
                ctl->sheets[h + 1] = ctl->sheets[h];
                ctl->sheets[h + 1]->height = h + 1;
            }
            ctl->sheets[height] = sht;
            ctl->top++;
        }

        sheet_refreshmap(ctl, sht->vx0, sht->vy0,
                              sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                              height);
        sheet_refreshsub(ctl, sht->vx0, sht->vy0,
                              sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize,
                              height, height);
    }
}

void sheet_refresh(struct SHEET *sht, int bx0, int by0, int bx1, int by1) {
    if (sht->height >= 0) {
        /*08g+08h：只刷新sht自己这一层，由map决定哪些像素属于它*/
        sheet_refreshsub(sht->ctl,
                         sht->vx0 + bx0, sht->vy0 + by0,
                         sht->vx0 + bx1, sht->vy0 + by1,
                         sht->height, sht->height);
    }
}

void sheet_slide(struct SHEET *sht, int vx0, int vy0) {
    struct SHTCTL *ctl = sht->ctl;
    int old_vx0 = sht->vx0;
    int old_vy0 = sht->vy0;
    sht->vx0 = vx0;
    sht->vy0 = vy0;
    if (sht->height >= 0) {
        sheet_refreshmap(ctl, old_vx0, old_vy0,
                              old_vx0 + sht->bxsize, old_vy0 + sht->bysize,
                              0);
        sheet_refreshsub(ctl, old_vx0, old_vy0,
                              old_vx0 + sht->bxsize, old_vy0 + sht->bysize,
                              0, sht->height - 1);

        sheet_refreshmap(ctl, vx0, vy0,
                              vx0 + sht->bxsize, vy0 + sht->bysize,
                              sht->height);
        sheet_refreshsub(ctl, vx0, vy0,
                              vx0 + sht->bxsize, vy0 + sht->bysize,
                              sht->height, sht->height);
    }
}

void sheet_free(struct SHEET *sht) {
    if (sht->height >= 0)
        sheet_updown(sht, -1);
    sht->flags = 0;
}