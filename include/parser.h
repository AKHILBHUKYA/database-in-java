#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

#define MAX_COLS 16
#define MAX_NAME 32
#define MAX_TEXT 128

typedef enum { COL_INT, COL_TEXT } ColType;

typedef struct {
    char    name[MAX_NAME];
    ColType type;
} Column;

typedef struct {
    int   i;
    char  text[MAX_TEXT];
} Value;

typedef enum { Q_CREATE, Q_INSERT, Q_SELECT, Q_UPDATE, Q_DELETE } QueryType;

typedef struct {
    char   table[MAX_NAME];
    int    ncols;
    Column cols[MAX_COLS];
} CreateQuery;

typedef struct {
    char  table[MAX_NAME];
    Value vals[MAX_COLS];
    int   nvals;
} InsertQuery;

typedef struct {
    char table[MAX_NAME];
    int  has_where;
    char wcol[MAX_NAME];
    Value wval;
} SelectQuery;

typedef struct {
    char  table[MAX_NAME];
    char  set_col[MAX_NAME];
    Value set_val;
    char  wcol[MAX_NAME];
    Value wval;
} UpdateQuery;

typedef struct {
    char table[MAX_NAME];
    char wcol[MAX_NAME];
    Value wval;
} DeleteQuery;

typedef struct {
    QueryType type;
    char err[256];
    union {
        CreateQuery create;
        InsertQuery insert;
        SelectQuery select;
        UpdateQuery update;
        DeleteQuery del;
    } u;
} Query;

/* Returns NULL on parse error; error message written into errbuf. */
Query *parse(const TokenList *tokens, char *errbuf, size_t errlen);
const char *query_type_name(QueryType t);

#endif
