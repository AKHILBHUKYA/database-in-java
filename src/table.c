#include "table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Page layout for table data pages:
 *   [0..3]  uint32 next_page  (0 = last page)
 *   [4..5]  uint16 num_rows
 *   [6..]   serialized rows
 * Row serialization (per table schema):
 *   COL_INT : 4 bytes little-endian
 *   COL_TEXT: uint16 length + bytes
 */

#define PAGE_HDR 6
#define MAX_ROW_SPACE (PAGE_SIZE - PAGE_HDR)

Row *row_new(int ncols) {
    Row *r = calloc(1, sizeof(Row));
    if (!r) return NULL;
    r->vals = calloc((size_t)ncols, sizeof(Value));
    if (!r->vals) { free(r); return NULL; }
    return r;
}

void row_free(Row *r) { if (r) { free(r->vals); free(r); } }

static size_t serialize_row(const TableMeta *meta, const Row *row, uint8_t *buf) {
    size_t off = 0;
    for (int c = 0; c < meta->ncols; c++) {
        if (meta->cols[c].type == COL_INT) {
            int32_t v = row->vals[c].i;
            memcpy(buf + off, &v, 4);
            off += 4;
        } else {
            uint16_t len = (uint16_t)strlen(row->vals[c].text);
            memcpy(buf + off, &len, 2); off += 2;
            memcpy(buf + off, row->vals[c].text, len); off += len;
        }
    }
    return off;
}

static size_t deserialize_row(const TableMeta *meta, Row *row,
                              const uint8_t *buf, size_t avail) {
    size_t off = 0;
    for (int c = 0; c < meta->ncols; c++) {
        if (meta->cols[c].type == COL_INT) {
            if (avail - off < 4) return 0;
            int32_t v; memcpy(&v, buf + off, 4); off += 4;
            row->vals[c].i = v;
            row->vals[c].text[0] = '\0';
        } else {
            if (avail - off < 2) return 0;
            uint16_t len; memcpy(&len, buf + off, 2); off += 2;
            if (avail - off < len || len >= MAX_TEXT) return 0;
            memcpy(row->vals[c].text, buf + off, len);
            row->vals[c].text[len] = '\0';
            row->vals[c].i = 0;
            off += len;
        }
    }
    return off;
}

int table_load(Pager *p, const TableMeta *meta, Row ***out_rows, int *out_n) {
    Row **rows = NULL;
    int n = 0, cap = 0;
    uint32_t page_no = meta->first_page;
    uint8_t buf[PAGE_SIZE];

    while (page_no != 0) {
        pager_read_page(p, page_no, buf);
        uint32_t next;
        uint16_t count;
        memcpy(&next, buf, 4);
        memcpy(&count, buf + 4, 2);

        size_t off = PAGE_HDR;
        for (int i = 0; i < count; i++) {
            Row *r = row_new(meta->ncols);
            if (!r) { goto oom; }
            size_t used = deserialize_row(meta, r, buf + off, PAGE_SIZE - off);
            if (used == 0) { row_free(r); goto oom; }
            off += used;
            if (n == cap) {
                cap = cap ? cap * 2 : 16;
                Row **tmp = realloc(rows, (size_t)cap * sizeof(Row *));
                if (!tmp) { row_free(r); goto oom; }
                rows = tmp;
            }
            rows[n++] = r;
        }
        page_no = next;
    }
    *out_rows = rows;
    *out_n = n;
    return 0;
oom:
    for (int i = 0; i < n; i++) row_free(rows[i]);
    free(rows);
    return -1;
}

int table_save(Pager *p, TableMeta *meta, Row **rows, int nrows) {
    uint8_t buf[PAGE_SIZE];
    uint32_t first = 0;

    if (nrows > 0) {
        first = pager_alloc_page(p);   /* start a fresh chain */
        uint32_t cur_page = first;
        int i = 0;
        while (i < nrows) {
            memset(buf, 0, PAGE_SIZE);
            uint16_t count = 0;
            size_t off = PAGE_HDR;

            while (i < nrows) {
                uint8_t rowbuf[MAX_ROW_SPACE];
                size_t rlen = serialize_row(meta, rows[i], rowbuf);
                if (off + rlen > PAGE_SIZE) break;
                memcpy(buf + off, rowbuf, rlen);
                off += rlen;
                i++;
                count++;
            }
            /* if a single row can't fit, that's a schema-too-large error */
            if (count == 0) {
                return -1;
            }
            uint32_t next_page = (i < nrows) ? pager_alloc_page(p) : 0;
            memcpy(buf, &next_page, 4);
            memcpy(buf + 4, &count, 2);
            pager_write_page(p, cur_page, buf);
            cur_page = next_page;
        }
    }

    meta->first_page = first;
    return 0;
}

void table_print_row(const TableMeta *meta, const Row *row) {
    for (int c = 0; c < meta->ncols; c++) {
        if (meta->cols[c].type == COL_INT)
            printf("%d", row->vals[c].i);
        else
            printf("%s", row->vals[c].text);
        if (c < meta->ncols - 1) printf(" | ");
    }
    printf("\n");
}
