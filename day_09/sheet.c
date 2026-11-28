#include "bootpack.h"

struct SHTCTL *shtctl_init(uint32_t *vram, int xsize, int ysize, int ppsl) {
    uint64_t p = mem_alloc(sizeof(struct SHTCTL));
    if (p == 0)
        return 0;

    struct SHTCTL *ctl = (struct SHTCTL *)p;
    ctl->vram  = vram;
    ctl->xsize = xsize;
    ctl->ysize = ysize;
    ctl->ppsl  = ppsl;
    ctl->top   = -1;
    for (int i = 0; i < MAX_SHEETS; i++)
        ctl->sheets0[i].flags = 0;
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
    sht->buf    = buf;
    sht->bxsize = xsize;
    sht->bysize = ysize;
    sht->col_inv = col_inv;
}

static void sheet_refreshsub(struct SHTCTL *ctl,
                             int vx0, int vy0, int vx1, int vy1) {
    uint32_t *vram = ctl->vram;

    for (int h = 0; h <= ctl->top; h++) {
        struct SHEET *sht = ctl->sheets[h];
        uint32_t *buf = sht->buf;

        int bx0 = vx0 - sht->vx0;
        int by0 = vy0 - sht->vy0;
        int bx1 = vx1 - sht->vx0;
        int by1 = vy1 - sht->vy0;

        if (bx0 < 0)            bx0 = 0;
        if (by0 < 0)            by0 = 0;
        if (bx1 > sht->bxsize)  bx1 = sht->bxsize;
        if (by1 > sht->bysize)  by1 = sht->bysize;

        for (int by = by0; by < by1; by++) {
            int vy = sht->vy0 + by;
            for (int bx = bx0; bx < bx1; bx++) {
                int vx = sht->vx0 + bx;
                uint32_t c = buf[by * sht->bxsize + bx];
                if (c != sht->col_inv)
                    vram[vy * ctl->ppsl + vx] = c;
            }
        }
    }
}

void sheet_updown(struct SHTCTL *ctl, struct SHEET *sht, int height) {
    int h, old = sht->height;

    if (height > ctl->top + 1)
        height = ctl->top + 1;
    if (height < -1)
        height = -1;
    sht->height = height;

    if (old > height) {
        if (height >= 0) {
            for (h = old; h > height; h--) {
                ctl->sheets[h] = ctl->sheets[h - 1];
                ctl->sheets[h]->height = h;
            }
            ctl->sheets[height] = sht;
        } else {
            if (ctl->top > old) {
                for (h = old; h < ctl->top; h++) {
                    ctl->sheets[h] = ctl->sheets[h + 1];
                    ctl->sheets[h]->height = h;
                }
            }
            ctl->top--;
        }
        sheet_refreshsub(ctl, sht->vx0, sht->vy0,
                              sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize);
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
        sheet_refreshsub(ctl, sht->vx0, sht->vy0,
                              sht->vx0 + sht->bxsize, sht->vy0 + sht->bysize);
    }
}

void sheet_refresh(struct SHTCTL *ctl, struct SHEET *sht,
                   int bx0, int by0, int bx1, int by1) {
    if (sht->height >= 0) {
        sheet_refreshsub(ctl,
                         sht->vx0 + bx0, sht->vy0 + by0,
                         sht->vx0 + bx1, sht->vy0 + by1);
    }
}

void sheet_slide(struct SHTCTL *ctl, struct SHEET *sht, int vx0, int vy0) {
    int old_vx0 = sht->vx0;
    int old_vy0 = sht->vy0;
    sht->vx0 = vx0;
    sht->vy0 = vy0;
    if (sht->height >= 0) {
        sheet_refreshsub(ctl, old_vx0, old_vy0,
                              old_vx0 + sht->bxsize, old_vy0 + sht->bysize);
        sheet_refreshsub(ctl, vx0, vy0,
                              vx0 + sht->bxsize, vy0 + sht->bysize);
    }
}

void sheet_free(struct SHTCTL *ctl, struct SHEET *sht) {
    if (sht->height >= 0)
        sheet_updown(ctl, sht, -1);
    sht->flags = 0;
}