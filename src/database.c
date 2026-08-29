#include "database.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Catalog layout (page 0 of the database file):
 *   [0..3]   magic "SDB1"
 *   [4..7]   uint32 num_tables
 *   then per table (fixed 256-byte slots):
 *     [0..31]  table name
 *     [32..35] int ncols
 *     [36..39] uint32 first_page
 *     then ncols column slots of 40 bytes each: name[32] + type int
 */
#define CATALOG_MAGIC "SDB1"
#define COL_SLOT 40
#define TABLE_SLOT 256

Database *db_open(const char *path) {
    Database *db = calloc(1, sizeof(Database));
    if (!db) return NULL;
    db->pager = pager_open(path);
    if (!db->pager) { free(db); return NULL; }

    uint8_t buf[PAGE_SIZE];
    pager_read_page(db->pager, 0, buf);

    uint32_t num_tables = 0;
    if (memcmp(buf, CATALOG_MAGIC, 4) == 0) {
        memcpy(&num_tables, buf + 4, 4);
        if (num_tables > MAX_TABLES) num_tables = MAX_TABLES;
        for (uint32_t t = 0; t < num_tables; t++) {
            uint8_t *slot = buf + 8 + (size_t)t * TABLE_SLOT;
            TableMeta *m = &db->tables[db->num_tables];
            memcpy(m->name, slot, MAX_NAME);
            m->name[MAX_NAME - 1] = '\0';
            memcpy(&m->ncols, slot + 32, 4);
            memcpy(&m->first_page, slot + 36, 4);
            if (m->ncols > MAX_COLS) m->ncols = MAX_COLS;
            for (int c = 0; c < m->ncols; c++) {
                uint8_t *cs = slot + 40 + (size_t)c * COL_SLOT;
                memcpy(m->cols[c].name, cs, MAX_NAME);
                m->cols[c].name[MAX_NAME - 1] = '\0';
                int type; memcpy(&type, cs + 32, 4);
                m->cols[c].type = (type == COL_TEXT) ? COL_TEXT : COL_INT;
            }
            db->num_tables++;
        }
    } else {
        /* fresh database file */
        memcpy(buf, CATALOG_MAGIC, 4);
        num_tables = 0;
        memcpy(buf + 4, &num_tables, 4);
        pager_write_page(db->pager, 0, buf);
        pager_flush(db->pager);
    }
    return db;
}

TableMeta *db_find_table(Database *db, const char *name) {
    for (int i = 0; i < db->num_tables; i++)
        if (strcmp(db->tables[i].name, name) == 0)
            return &db->tables[i];
    return NULL;
}

int db_create_table(Database *db, const char *name,
                    int ncols, const Column *cols, char *err, size_t errlen) {
    if (db_find_table(db, name)) {
        snprintf(err, errlen, "Table '%s' already exists.", name);
        return -1;
    }
    if (db->num_tables >= MAX_TABLES) {
        snprintf(err, errlen, "Cannot create table '%s': maximum of %d tables reached.",
                 name, MAX_TABLES);
        return -1;
    }
    TableMeta *m = &db->tables[db->num_tables++];
    snprintf(m->name, MAX_NAME, "%s", name);
    m->ncols = ncols;
    m->first_page = 0;
    for (int c = 0; c < ncols; c++) m->cols[c] = cols[c];
    db_save_catalog(db);
    return 0;
}

void db_save_catalog(Database *db) {
    uint8_t buf[PAGE_SIZE];
    memset(buf, 0, PAGE_SIZE);
    memcpy(buf, CATALOG_MAGIC, 4);
    uint32_t n = (uint32_t)db->num_tables;
    memcpy(buf + 4, &n, 4);
    for (int t = 0; t < db->num_tables; t++) {
        uint8_t *slot = buf + 8 + (size_t)t * TABLE_SLOT;
        TableMeta *m = &db->tables[t];
        memcpy(slot, m->name, MAX_NAME);
        memcpy(slot + 32, &m->ncols, 4);
        memcpy(slot + 36, &m->first_page, 4);
        for (int c = 0; c < m->ncols; c++) {
            uint8_t *cs = slot + 40 + (size_t)c * COL_SLOT;
            memcpy(cs, m->cols[c].name, MAX_NAME);
            int type = (int)m->cols[c].type;
            memcpy(cs + 32, &type, 4);
        }
    }
    pager_write_page(db->pager, 0, buf);
}

void db_close(Database *db) {
    if (!db) return;
    db_save_catalog(db);
    pager_flush(db->pager);
    pager_close(db->pager);
    free(db);
}
