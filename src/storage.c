#include "storage.h"
#include <stdlib.h>
#include <string.h>

Pager *pager_open(const char *path) {
    Pager *p = calloc(1, sizeof(Pager));
    if (!p) return NULL;
    /* open for read/write, create if missing */
    p->file = fopen(path, "r+b");
    if (!p->file) p->file = fopen(path, "w+b");
    if (!p->file) { free(p); return NULL; }
    snprintf(p->path, sizeof(p->path), "%s", path);
    return p;
}

void pager_read_page(Pager *p, uint32_t page_no, uint8_t *buf) {
    memset(buf, 0, PAGE_SIZE);
    fseek(p->file, (long)page_no * PAGE_SIZE, SEEK_SET);
    fread(buf, 1, PAGE_SIZE, p->file);
    clearerr(p->file);
}

void pager_write_page(Pager *p, uint32_t page_no, const uint8_t *buf) {
    fseek(p->file, (long)page_no * PAGE_SIZE, SEEK_SET);
    fwrite(buf, 1, PAGE_SIZE, p->file);
}

uint32_t pager_num_pages(Pager *p) {
    fseek(p->file, 0, SEEK_END);
    long size = ftell(p->file);
    return (uint32_t)(size / PAGE_SIZE);
}

uint32_t pager_alloc_page(Pager *p) {
    uint32_t n = pager_num_pages(p);
    static uint8_t zero[PAGE_SIZE];
    memset(zero, 0, PAGE_SIZE);
    pager_write_page(p, n, zero);
    return n;
}

void pager_flush(Pager *p) { fflush(p->file); }

void pager_close(Pager *p) {
    if (!p) return;
    if (p->file) fclose(p->file);
    free(p);
}
