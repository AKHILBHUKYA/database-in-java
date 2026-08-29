#include "lexer.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX_TEXT 128

static void add_token(TokenList *tl, TokenType type, const char *text,
                      long line, long col) {
    Token *t = &tl->tokens[tl->count++];
    t->type = type;
    t->line = line;
    t->col  = col;
    snprintf(t->text, sizeof(t->text), "%s", text ? text : "");
}

static struct { const char *kw; TokenType type; } keywords[] = {
    {"CREATE", TK_CREATE}, {"TABLE", TK_TABLE}, {"INSERT", TK_INSERT},
    {"INTO", TK_INTO}, {"VALUES", TK_VALUES}, {"SELECT", TK_SELECT},
    {"FROM", TK_FROM}, {"UPDATE", TK_UPDATE}, {"SET", TK_SET},
    {"DELETE", TK_DELETE}, {"WHERE", TK_WHERE}, {"INT", TK_INT},
    {"TEXT", TK_TEXT},
};

TokenList lex(const char *input) {
    TokenList tl = {0};
    long line = 1, col = 1;
    const char *s = input;

    while (*s) {
        if (*s == '\n') { line++; col = 1; s++; continue; }
        if (isspace((unsigned char)*s)) { col++; s++; continue; }

        if (*s == '(') { add_token(&tl, TK_LPAREN, "(", line, col); s++; col++; continue; }
        if (*s == ')') { add_token(&tl, TK_RPAREN, ")", line, col); s++; col++; continue; }
        if (*s == ',') { add_token(&tl, TK_COMMA, ",", line, col); s++; col++; continue; }
        if (*s == ';') { add_token(&tl, TK_SEMICOLON, ";", line, col); s++; col++; continue; }
        if (*s == '=') { add_token(&tl, TK_EQ, "=", line, col); s++; col++; continue; }
        if (*s == '*') { add_token(&tl, TK_STAR, "*", line, col); s++; col++; continue; }

        if (*s == '\'') { /* string literal */
            long start_col = col;
            s++; col++;
            char buf[MAX_TEXT]; size_t n = 0;
            while (*s && *s != '\'') {
                if (n < sizeof(buf) - 1) buf[n++] = *s;
                s++; col++;
            }
            if (*s != '\'') {
                add_token(&tl, TK_ERROR, NULL, line, start_col);
                snprintf(tl.tokens[tl.count-1].text, 128,
                         "unterminated string at line %ld", line);
                return tl;
            }
            s++; col++;
            buf[n] = '\0';
            add_token(&tl, TK_STR_LIT, buf, line, start_col);
            continue;
        }

        if (isdigit((unsigned char)*s)) {
            long start_col = col;
            char buf[64]; size_t n = 0;
            while (isdigit((unsigned char)*s)) {
                if (n < sizeof(buf) - 1) buf[n++] = *s;
                s++; col++;
            }
            buf[n] = '\0';
            add_token(&tl, TK_INT_LIT, buf, line, start_col);
            continue;
        }

        if (isalpha((unsigned char)*s) || *s == '_') {
            long start_col = col;
            char buf[128]; size_t n = 0;
            while (isalnum((unsigned char)*s) || *s == '_') {
                if (n < sizeof(buf) - 1) buf[n++] = *s;
                s++; col++;
            }
            buf[n] = '\0';
            TokenType kt = TK_IDENT;
            for (size_t i = 0; i < sizeof(keywords)/sizeof(keywords[0]); i++) {
                if (strcmp(buf, keywords[i].kw) == 0) { kt = keywords[i].type; break; }
            }
            add_token(&tl, kt, buf, line, start_col);
            continue;
        }

        add_token(&tl, TK_ERROR, NULL, line, col);
        snprintf(tl.tokens[tl.count-1].text, 128,
                 "unexpected character '%c' at line %ld, column %ld", *s, line, col);
        return tl;
    }
    add_token(&tl, TK_EOF, "", line, col);
    return tl;
}
