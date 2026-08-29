#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const TokenList *tl;
    int   pos;
    char *err;
    size_t errlen;
} Parser;

static const Token *cur(Parser *p)  { return &p->tl->tokens[p->pos]; }

static void fail(Parser *p, const char *msg) {
    if (p->err && p->errlen) snprintf(p->err, p->errlen, "Syntax error: %s", msg);
}

static int accept(Parser *p, TokenType t) {
    if (cur(p)->type == t) { p->pos++; return 1; }
    return 0;
}

static int expect(Parser *p, TokenType t, const char *what) {
    if (accept(p, t)) return 1;
    char buf[192];
    snprintf(buf, sizeof(buf), "expected %s near '%s' (line %ld)",
             what, cur(p)->text[0] ? cur(p)->text : "end of input", cur(p)->line);
    fail(p, buf);
    return 0;
}

static int parse_value(Parser *p, Value *v) {
    if (cur(p)->type == TK_INT_LIT) {
        v->i = atoi(cur(p)->text);
        v->text[0] = '\0';
        p->pos++;
        return 1;
    }
    if (cur(p)->type == TK_STR_LIT) {
        snprintf(v->text, MAX_TEXT, "%s", cur(p)->text);
        v->i = 0;
        p->pos++;
        return 1;
    }
    fail(p, "expected integer or string literal");
    return 0;
}

static Query *new_query(Parser *p, QueryType t) {
    Query *q = calloc(1, sizeof(Query));
    if (!q) { fail(p, "out of memory"); return NULL; }
    q->type = t;
    return q;
}

static Query *parse_create(Parser *p) {
    if (!expect(p, TK_TABLE, "keyword TABLE")) return NULL;
    if (!expect(p, TK_IDENT, "table name")) return NULL;
    Query *q = new_query(p, Q_CREATE);
    if (!q) return NULL;
    strncpy(q->u.create.table, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); q->u.create.table[MAX_NAME - 1] = '\0';

    if (!expect(p, TK_LPAREN, "'('")) { free(q); return NULL; }

    int ncols = 0;
    for (;;) {
        if (!expect(p, TK_IDENT, "column name")) { free(q); return NULL; }
        strncpy(q->u.create.cols[ncols].name, p->tl->tokens[p->pos-1].text, MAX_NAME - 1);
        q->u.create.cols[ncols].name[MAX_NAME - 1] = '\0';
        if (cur(p)->type == TK_INT)       q->u.create.cols[ncols].type = COL_INT;
        else if (cur(p)->type == TK_TEXT) q->u.create.cols[ncols].type = COL_TEXT;
        else { fail(p, "expected column type INT or TEXT"); free(q); return NULL; }
        p->pos++;
        ncols++;
        if (accept(p, TK_COMMA)) continue;
        break;
    }
    q->u.create.ncols = ncols;
    if (!expect(p, TK_RPAREN, "')'")) { free(q); return NULL; }
    return q;
}

static Query *parse_insert(Parser *p) {
    if (!expect(p, TK_INTO, "keyword INTO")) return NULL;
    if (!expect(p, TK_IDENT, "table name")) return NULL;
    Query *q = new_query(p, Q_INSERT);
    if (!q) return NULL;
    strncpy(q->u.insert.table, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); q->u.insert.table[MAX_NAME - 1] = '\0';

    if (!expect(p, TK_VALUES, "keyword VALUES")) { free(q); return NULL; }
    if (!expect(p, TK_LPAREN, "'('")) { free(q); return NULL; }

    int n = 0;
    for (;;) {
        if (!parse_value(p, &q->u.insert.vals[n])) { free(q); return NULL; }
        n++;
        if (accept(p, TK_COMMA)) continue;
        break;
    }
    q->u.insert.nvals = n;
    if (!expect(p, TK_RPAREN, "')'")) { free(q); return NULL; }
    return q;
}

/* Parses: column = value   (used by WHERE and SET) */
static int parse_condition(Parser *p, char *col, Value *val) {
    if (!expect(p, TK_IDENT, "column name")) return 0;
    strncpy(col, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); col[MAX_NAME - 1] = '\0';
    if (!expect(p, TK_EQ, "'='")) return 0;
    return parse_value(p, val);
}

static Query *parse_select(Parser *p) {
    if (!expect(p, TK_STAR, "'*'")) return NULL;
    if (!expect(p, TK_FROM, "keyword FROM")) return NULL;
    if (!expect(p, TK_IDENT, "table name")) return NULL;
    Query *q = new_query(p, Q_SELECT);
    if (!q) return NULL;
    strncpy(q->u.select.table, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); q->u.select.table[MAX_NAME - 1] = '\0';
    q->u.select.has_where = 0;

    if (cur(p)->type == TK_WHERE) {
        p->pos++;
        q->u.select.has_where = 1;
        if (!parse_condition(p, q->u.select.wcol, &q->u.select.wval)) {
            free(q); return NULL;
        }
    }
    return q;
}

static Query *parse_update(Parser *p) {
    if (!expect(p, TK_IDENT, "table name")) return NULL;
    Query *q = new_query(p, Q_UPDATE);
    if (!q) return NULL;
    strncpy(q->u.update.table, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); q->u.update.table[MAX_NAME - 1] = '\0';

    if (!expect(p, TK_SET, "keyword SET")) { free(q); return NULL; }
    if (!parse_condition(p, q->u.update.set_col, &q->u.update.set_val)) {
        free(q); return NULL;
    }
    if (!expect(p, TK_WHERE, "keyword WHERE (WHERE is required in UPDATE)")) {
        free(q); return NULL;
    }
    if (!parse_condition(p, q->u.update.wcol, &q->u.update.wval)) {
        free(q); return NULL;
    }
    return q;
}

static Query *parse_delete(Parser *p) {
    if (!expect(p, TK_FROM, "keyword FROM")) return NULL;
    if (!expect(p, TK_IDENT, "table name")) return NULL;
    Query *q = new_query(p, Q_DELETE);
    if (!q) return NULL;
    strncpy(q->u.del.table, p->tl->tokens[p->pos-1].text, MAX_NAME - 1); q->u.del.table[MAX_NAME - 1] = '\0';
    if (!expect(p, TK_WHERE, "keyword WHERE (WHERE is required in DELETE)")) {
        free(q); return NULL;
    }
    if (!parse_condition(p, q->u.del.wcol, &q->u.del.wval)) {
        free(q); return NULL;
    }
    return q;
}

Query *parse(const TokenList *tokens, char *errbuf, size_t errlen) {
    Parser p = { tokens, 0, errbuf, errlen };
    if (errbuf && errlen) errbuf[0] = '\0';

    if (cur(&p)->type == TK_EOF) return NULL;   /* empty input */

    Query *q = NULL;
    switch (cur(&p)->type) {
        case TK_CREATE: p.pos++; q = parse_create(&p); break;
        case TK_INSERT: p.pos++; q = parse_insert(&p); break;
        case TK_SELECT: p.pos++; q = parse_select(&p); break;
        case TK_UPDATE: p.pos++; q = parse_update(&p); break;
        case TK_DELETE: p.pos++; q = parse_delete(&p); break;
        default:
            fail(&p, "unknown statement");
            return NULL;
    }
    if (!q) return NULL;

    accept(&p, TK_SEMICOLON);
    if (cur(&p)->type != TK_EOF) {
        fail(&p, "unexpected extra input after statement");
        free(q);
        return NULL;
    }
    return q;
}

const char *query_type_name(QueryType t) {
    switch (t) {
        case Q_CREATE: return "CREATE";
        case Q_INSERT: return "INSERT";
        case Q_SELECT: return "SELECT";
        case Q_UPDATE: return "UPDATE";
        case Q_DELETE: return "DELETE";
    }
    return "?";
}
