#include "bootpack.h"

static struct FAT_BPB *bpb;
static uint32_t root_dir_start_byte;
static uint32_t data_region_start_byte;

void fat_init(void) {
    bpb = (struct FAT_BPB *)DISK_IMAGE_ADDR;

    /* 根目录起始字节偏移 = (RsvdSecCnt + NumFATs * FATSz16) * BytsPerSec */
    uint32_t root_dir_sector = bpb->reserved_sector_count +
                               (bpb->num_fats * bpb->fat_size_16);
    root_dir_start_byte = root_dir_sector * bpb->bytes_per_sector;

    /* 根目录占用的扇区数 = ceil(RootEntCnt * 32 / BytsPerSec) */
    uint32_t root_dir_sectors = ((bpb->root_entry_count * 32) +
                                 (bpb->bytes_per_sector - 1)) / bpb->bytes_per_sector;

    /* 数据区起始 = (RsvdSecCnt + NumFATs * FATSz16 + RootDirSectors) * BytsPerSec */
    uint32_t first_data_sector = root_dir_sector + root_dir_sectors;
    data_region_start_byte = first_data_sector * bpb->bytes_per_sector;
}

/* 簇号->内存指针 */
static uint8_t *fat_cluster_to_addr(uint32_t cluster) {
    if (cluster == 0)
        return (uint8_t *)(DISK_IMAGE_ADDR + root_dir_start_byte);

    uint32_t offset = data_region_start_byte +
                      (cluster - 2) * bpb->sectors_per_cluster * bpb->bytes_per_sector;
    return (uint8_t *)(DISK_IMAGE_ADDR + offset);
}

/* 查 FAT 表获取下一簇（0 = 链尾） */
static uint32_t fat_next_cluster(uint32_t cluster) {
    uint32_t fat_offset = cluster * 2;   /* FAT16 每项 2 字节 */
    uint32_t fat_sector = bpb->reserved_sector_count + (fat_offset / bpb->bytes_per_sector);
    uint32_t ent_offset = fat_offset % bpb->bytes_per_sector;
    uint8_t *fat_base = (uint8_t *)(DISK_IMAGE_ADDR + fat_sector * bpb->bytes_per_sector);
    uint32_t next = *(uint16_t *)(fat_base + ent_offset);
    if (next >= 0xFFF8)
        return 0;
    return next;
}

/* 解析 8.3 短文件名 */
static void fat_read_name(const struct FAT_DIRENT *entry, char *base, char *ext) {
    for (int i = 0; i < 8; i++) base[i] = entry->name[i];
    base[8] = 0;
    for (int i = 7; i >= 0 && base[i] == ' '; i--) base[i] = 0;

    for (int i = 0; i < 3; i++) ext[i] = entry->name[8 + i];
    ext[3] = 0;
    for (int i = 2; i >= 0 && ext[i] == ' '; i--) ext[i] = 0;
}

/* 获取当前目录的总目录项数 */
static int fat_current_entries(int current_dir_cluster) {
    if (current_dir_cluster == 0)
        return bpb->root_entry_count;
    return (bpb->bytes_per_sector / 32) * bpb->sectors_per_cluster;
}

int cmd_change_dir(struct CONSOLE *cons, const char *dirname) {
	for (char *p = dirname; *p != 0x00; p++) {
		if (*p >= 'a' && *p <= 'z') *p -= 0x20;
	}
	
    if (strcmp(dirname, ".") == 0)
        return 1;

    if (strcmp(dirname, "..") == 0) {
        if (cons->current_dir_cluster == 0)
            return 1;

        uint32_t cluster = cons->current_dir_cluster;
        int done = 0;
        while (!done) {
            uint8_t *dir_base = fat_cluster_to_addr(cluster);
            int total = fat_current_entries(cons->current_dir_cluster);

            for (int i = 0; i < total; i++) {
                struct FAT_DIRENT *entry = (struct FAT_DIRENT *)(dir_base + i * 32);
                if (entry->name[0] == 0x00) { done = 1; break; }
                if (entry->attr == FAT_ATTR_LONG_NAME) continue;
                char b[9], e[4];
                fat_read_name(entry, b, e);
                if (strcmp(b, "..") == 0) {
                    uint32_t next = (entry->fst_clus_hi << 16) | entry->fst_clus_lo;
                    cons->current_dir_cluster = next;

                    int len = strlen(cons->current_path);
                    while (len > 1 && cons->current_path[len - 1] != '\\') len--;
                    if (len > 1) len--;
                    cons->current_path[len] = 0;
                    if (cons->current_path[0] == 0) strcpy(cons->current_path, "\\");
                    return 1;
                }
            }
            if (done) break;
            cluster = fat_next_cluster(cluster);
            if (cluster == 0) break;
        }
        return 0;
    }

    uint32_t cluster = cons->current_dir_cluster;
    int done = 0;
    while (!done) {
        uint8_t *dir_base = fat_cluster_to_addr(cluster);
        int total = fat_current_entries(cons->current_dir_cluster);

        for (int i = 0; i < total; i++) {
            struct FAT_DIRENT *entry = (struct FAT_DIRENT *)(dir_base + i * 32);
            if (entry->name[0] == 0x00) { done = 1; break; }
            if (entry->attr == FAT_ATTR_LONG_NAME) continue;
            if (!(entry->attr & FAT_ATTR_DIRECTORY)) continue;

            char b[9], e[4];
            fat_read_name(entry, b, e);
            if (strcmp(b, dirname) == 0) {
                uint32_t next = (entry->fst_clus_hi << 16) | entry->fst_clus_lo;
                if (next == 0) return 0;
                cons->current_dir_cluster = next;

                int len = strlen(cons->current_path);
                if (len > 1) {
                    cons->current_path[len]     = '\\';
                    cons->current_path[len + 1] = 0;
                }
                int pos  = strlen(cons->current_path);
                int nlen = strlen(dirname);
                for (int k = 0; k < nlen; k++)
                    cons->current_path[pos + k] = dirname[k];
                cons->current_path[pos + nlen] = 0;
                return 1;
            }
        }
        if (done) break;
        if (cons->current_dir_cluster == 0) break;
        cluster = fat_next_cluster(cluster);
        if (cluster == 0) break;
    }
    return 0;
}

void cmd_dir(struct CONSOLE *cons) {
    uint32_t cluster = cons->current_dir_cluster;
    char s[80], base[9], ext[4];
    int file_cnt = 0, dir_cnt = 0, total_size = 0;
    int done = 0;

	cons_newline(cons);
    sprintf(s, " Directory of A:%s", cons->current_path);
	cons_putstr(cons, s);
	cons_newline(cons);

    while (!done) {
        uint8_t *dir_base = fat_cluster_to_addr(cluster);
        int total = fat_current_entries(cons->current_dir_cluster);

        for (int i = 0; i < total; i++) {
            struct FAT_DIRENT *entry = (struct FAT_DIRENT *)(dir_base + i * 32);
            if (entry->name[0] == 0x00) { done = 1; break; }
            if (entry->name[0] == (uint8_t)0xE5) continue;
            if (entry->attr == FAT_ATTR_LONG_NAME) continue;
            if (entry->attr & 0x08) continue;

            fat_read_name(entry, base, ext);
            if (strcmp(base, ".") == 0 || strcmp(base, "..") == 0) continue;

            if (entry->attr & FAT_ATTR_DIRECTORY) {
                sprintf(s, "  <DIR>               %s", base);
                dir_cnt++;
            } else {
                if (ext[0])
                    sprintf(s, "        %12d  %s.%s", entry->file_size, base, ext);
                else
                    sprintf(s, "        %12d  %s", entry->file_size, base);
                file_cnt++;
                total_size += entry->file_size;
            }
            cons_putstr(cons, s);
			cons_newline(cons);
        }

        if (done) break;
        if (cons->current_dir_cluster == 0) break;
        cluster = fat_next_cluster(cluster);
        if (cluster == 0) break;
    }

    sprintf(s, "%8d File(s) %12d bytes", file_cnt, total_size);
	cons_putstr(cons, s);
	cons_newline(cons);
    sprintf(s, "%8d Dir(s)", dir_cnt);
	cons_putstr(cons, s);
	cons_newline(cons);
	cons_newline(cons);
	return;
}

struct FAT_DIRENT *fat_find_entry(uint32_t current_dir_cluster, const char *name) {
    char upper_name[64];
    int i = 0;
    while (name[i] && i < 63) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        upper_name[i++] = c;
    }
    upper_name[i] = 0;

    uint32_t cluster = current_dir_cluster;
    int done = 0;

    while (!done) {
        uint8_t *dir_base = fat_cluster_to_addr(cluster);
        int total = fat_current_entries(current_dir_cluster);

        for (int j = 0; j < total; j++) {
            struct FAT_DIRENT *entry = (struct FAT_DIRENT *)(dir_base + j * 32);
            if (entry->name[0] == 0x00) return 0;
            if (entry->name[0] == (uint8_t)0xE5) continue;
            if (entry->attr == FAT_ATTR_LONG_NAME) continue;
            if (entry->attr & 0x08) continue;

            char base[9], ext[4];
            fat_read_name(entry, base, ext);
            if (strcmp(base, ".") == 0 || strcmp(base, "..") == 0) continue;

            char fullname[13];
            int idx = 0;
            for (int k = 0; base[k]; k++) fullname[idx++] = base[k];
            if (ext[0]) {
                fullname[idx++] = '.';
                for (int k = 0; ext[k]; k++) fullname[idx++] = ext[k];
            }
            fullname[idx] = 0;

            if (strcmp(fullname, upper_name) == 0) {
                return entry;
            }
        }
        if (current_dir_cluster == 0) break;
        cluster = fat_next_cluster(cluster);
        if (cluster == 0) break;
    }
    return 0;
}




void fat_load_file(struct FAT_DIRENT *entry, void *buf) {
    uint32_t cluster = (entry->fst_clus_hi << 16) | entry->fst_clus_lo;
    uint32_t size = entry->file_size;
    uint8_t *dst = (uint8_t *)buf;
    uint32_t cluster_size = bpb->sectors_per_cluster * bpb->bytes_per_sector;

    while (size > 0 && cluster != 0) {
        uint8_t *src = fat_cluster_to_addr(cluster);
        uint32_t read_bytes = (size < cluster_size) ? size : cluster_size;
        memcpy(dst, src, read_bytes);
        dst += read_bytes;
        size -= read_bytes;
        
        if (size > 0) {
            cluster = fat_next_cluster(cluster);
        }
    }
}
