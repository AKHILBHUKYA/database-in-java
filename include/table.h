#ifndef TABLE_H
#define TABLE_H

#include <stdint.h>
#include "parser.h"
#include "storage.h"

typedef struct {
    char      name[MAX_NAME];
    int       ncols;
    Column    cols[MAX_COLS];
    uint32_t  first_page;   /* 0 = no data pages yet */
} TableMeta;

typedef struct {
    Value *vals;
} Row;

Row *row_new(int ncols);
void row_free(Row *r);

int  table_load(Pager *p, const TableMeta *meta, Row ***rows, int *nrows);
int  table_save(Pager *p, TableMeta *meta, Row **rows, int nrows);
void table_print_row(const TableMeta *meta, const Row *row);

#endif
