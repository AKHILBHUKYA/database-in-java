#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef enum {
    TK_CREATE, TK_TABLE, TK_INSERT, TK_INTO, TK_VALUES,
    TK_SELECT, TK_FROM, TK_UPDATE, TK_SET, TK_DELETE,
    TK_WHERE, TK_INT, TK_TEXT,
    TK_LPAREN, TK_RPAREN, TK_COMMA, TK_SEMICOLON,
    TK_EQ, TK_STAR,
    TK_INT_LIT, TK_STR_LIT, TK_IDENT,
    TK_EOF, TK_ERROR
} TokenType;

typedef struct {
    TokenType type;
    char      text[128];
    long      line;
    long      col;
} Token;

typedef struct {
    Token tokens[512];
    int   count;
    int   pos;
} TokenList;

TokenList lex(const char *input);

#endif
