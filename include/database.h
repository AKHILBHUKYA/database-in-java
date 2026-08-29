#ifndef DATABASE_H
#define DATABASE_H

#include "storage.h"
#include "table.h"
#include "parser.h"

#define MAX_TABLES 6

typedef struct {
    Pager     *pager;
    int        num_tables;
    TableMeta  tables[MAX_TABLES];
} Database;

Database *db_open(const char *path);
void      db_close(Database *db);
TableMeta *db_find_table(Database *db, const char *name);
int       db_create_table(Database *db, const char *name,
                          int ncols, const Column *cols, char *err, size_t errlen);
void      db_save_catalog(Database *db);

#endif
