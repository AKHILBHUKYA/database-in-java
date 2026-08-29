#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>
#include <stdio.h>

#define PAGE_SIZE 4096

typedef struct {
    FILE  *file;
    char   path[256];
} Pager;

Pager   *pager_open(const char *path);
void     pager_read_page(Pager *p, uint32_t page_no, uint8_t *buf);
void     pager_write_page(Pager *p, uint32_t page_no, const uint8_t *buf);
uint32_t pager_num_pages(Pager *p);
uint32_t pager_alloc_page(Pager *p);   /* returns page number of new zeroed page */
void     pager_flush(Pager *p);
void     pager_close(Pager *p);

#endif
