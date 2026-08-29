#include "executor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int find_col(const TableMeta *m, const char *name) {
    for (int c = 0; c < m->ncols; c++)
        if (strcmp(m->cols[c].name, name) == 0) return c;
    return -1;
}

static int value_matches(const TableMeta *m, int col, const Value *v, const Row *r) {
    if (m->cols[col].type == COL_INT)
        return r->vals[col].i == v->i;
    return strcmp(r->vals[col].text, v->text) == 0;
}

static void exec_create(Database *db, Query *q) {
    char err[256];
    if (db_create_table(db, q->u.create.table,
                        q->u.create.ncols, q->u.create.cols, err, sizeof(err)) != 0) {
        printf("Error: %s\n", err);
        return;
    }
    printf("Table '%s' created.\n", q->u.create.table);
}

static void exec_insert(Database *db, Query *q) {
    TableMeta *m = db_find_table(db, q->u.insert.table);
    if (!m) {
        printf("Error: Table '%s' does not exist.\n", q->u.insert.table);
        return;
    }
    if (q->u.insert.nvals != m->ncols) {
        printf("Error: Table '%s' has %d columns; %d values supplied.\n",
               m->name, m->ncols, q->u.insert.nvals);
        return;
    }

    /* Basic type check: INT columns should not have a string literal */
    for (int c = 0; c < m->ncols; c++) {
        if (m->cols[c].type == COL_INT && q->u.insert.vals[c].text[0] != '\0') {
            printf("Error: Invalid value for integer column '%s'.\n", m->cols[c].name);
            return;
        }
        if (m->cols[c].type == COL_TEXT && q->u.insert.vals[c].text[0] == '\0'
            && q->u.insert.vals[c].i != 0) {
            /* INT literal given for TEXT column – coerce to string */
            snprintf(q->u.insert.vals[c].text, MAX_TEXT, "%d", q->u.insert.vals[c].i);
        }
    }

    Row **rows = NULL; int n = 0;
    if (table_load(db->pager, m, &rows, &n) != 0) {
        printf("Error: failed to read table '%s'.\n", m->name);
        return;
    }

    Row *r = row_new(m->ncols);
    if (!r) {
        for (int i = 0; i < n; i++) row_free(rows[i]);
        free(rows);
        printf("Error: out of memory.\n");
        return;
    }
    for (int c = 0; c < m->ncols; c++) r->vals[c] = q->u.insert.vals[c];

    Row **tmp = realloc(rows, (size_t)(n + 1) * sizeof(Row *));
    if (!tmp) {
        row_free(r);
        for (int i = 0; i < n; i++) row_free(rows[i]);
        free(rows);
        printf("Error: out of memory.\n");
        return;
    }
    rows = tmp;
    rows[n++] = r;

    if (table_save(db->pager, m, rows, n) != 0) {
        printf("Error: failed to write table '%s'.\n", m->name);
    } else {
        db_save_catalog(db);
        pager_flush(db->pager);
        printf("1 row inserted into '%s'.\n", m->name);
    }
    for (int i = 0; i < n; i++) row_free(rows[i]);
    free(rows);
}

static void exec_select(Database *db, Query *q) {
    TableMeta *m = db_find_table(db, q->u.select.table);
    if (!m) {
        printf("Error: Table '%s' does not exist.\n", q->u.select.table);
        return;
    }
    int wcol = -1;
    if (q->u.select.has_where) {
        wcol = find_col(m, q->u.select.wcol);
        if (wcol < 0) {
            printf("Error: Unknown column '%s'.\n", q->u.select.wcol);
            return;
        }
    }
    Row **rows = NULL; int n = 0;
    if (table_load(db->pager, m, &rows, &n) != 0) {
        printf("Error: failed to read table '%s'.\n", m->name);
        return;
    }
    /* header */
    for (int c = 0; c < m->ncols; c++) {
        printf("%s", m->cols[c].name);
        if (c < m->ncols - 1) printf(" | ");
    }
    printf("\n");
    int shown = 0;
    for (int i = 0; i < n; i++) {
        if (q->u.select.has_where &&
            !value_matches(m, wcol, &q->u.select.wval, rows[i]))
            continue;
        table_print_row(m, rows[i]);
        shown++;
    }
    printf("(%d row%s)\n", shown, shown == 1 ? "" : "s");
    for (int i = 0; i < n; i++) row_free(rows[i]);
    free(rows);
}

static void exec_update(Database *db, Query *q) {
    TableMeta *m = db_find_table(db, q->u.update.table);
    if (!m) {
        printf("Error: Table '%s' does not exist.\n", q->u.update.table);
        return;
    }
    int scol = find_col(m, q->u.update.set_col);
    int wcol = find_col(m, q->u.update.wcol);
    if (scol < 0) { printf("Error: Unknown column '%s'.\n", q->u.update.set_col); return; }
    if (wcol < 0) { printf("Error: Unknown column '%s'.\n", q->u.update.wcol); return; }
    if (m->cols[scol].type == COL_INT && q->u.update.set_val.text[0] != '\0') {
        printf("Error: Invalid integer value for column '%s'.\n", m->cols[scol].name);
        return;
    }

    Row **rows = NULL; int n = 0;
    if (table_load(db->pager, m, &rows, &n) != 0) {
        printf("Error: failed to read table '%s'.\n", m->name);
        return;
    }
    int updated = 0;
    for (int i = 0; i < n; i++) {
        if (value_matches(m, wcol, &q->u.update.wval, rows[i])) {
            rows[i]->vals[scol] = q->u.update.set_val;
            updated++;
        }
    }
    if (updated > 0 && table_save(db->pager, m, rows, n) != 0) {
        printf("Error: failed to write table '%s'.\n", m->name);
    } else {
        if (updated > 0) {
            db_save_catalog(db);
            pager_flush(db->pager);
        }
        printf("(%d row%s updated)\n", updated, updated == 1 ? "" : "s");
    }
    for (int i = 0; i < n; i++) row_free(rows[i]);
    free(rows);
}

static void exec_delete(Database *db, Query *q) {
    TableMeta *m = db_find_table(db, q->u.del.table);
    if (!m) {
        printf("Error: Table '%s' does not exist.\n", q->u.del.table);
        return;
    }
    int wcol = find_col(m, q->u.del.wcol);
    if (wcol < 0) { printf("Error: Unknown column '%s'.\n", q->u.del.wcol); return; }

    Row **rows = NULL; int n = 0;
    if (table_load(db->pager, m, &rows, &n) != 0) {
        printf("Error: failed to read table '%s'.\n", m->name);
        return;
    }
    Row **kept = calloc((size_t)(n > 0 ? n : 1), sizeof(Row *));
    if (!kept) {
        for (int i = 0; i < n; i++) row_free(rows[i]);
        free(rows);
        printf("Error: out of memory.\n");
        return;
    }
    int nk = 0, deleted = 0;
    for (int i = 0; i < n; i++) {
        if (value_matches(m, wcol, &q->u.del.wval, rows[i])) {
            row_free(rows[i]);
            deleted++;
        } else {
            kept[nk++] = rows[i];
        }
    }
    if (deleted > 0 && table_save(db->pager, m, kept, nk) != 0) {
        printf("Error: failed to write table '%s'.\n", m->name);
    } else {
        if (deleted > 0) {
            db_save_catalog(db);
            pager_flush(db->pager);
        }
        printf("(%d row%s deleted)\n", deleted, deleted == 1 ? "" : "s");
    }
    for (int i = 0; i < nk; i++) row_free(kept[i]);
    free(kept);
    free(rows);
}

void exec_query(Database *db, Query *q) {
    switch (q->type) {
        case Q_CREATE: exec_create(db, q); break;
        case Q_INSERT: exec_insert(db, q); break;
        case Q_SELECT: exec_select(db, q); break;
        case Q_UPDATE: exec_update(db, q); break;
        case Q_DELETE: exec_delete(db, q); break;
    }
}
