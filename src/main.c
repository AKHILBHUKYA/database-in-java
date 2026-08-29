#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "lexer.h"
#include "parser.h"
#include "database.h"
#include "executor.h"

#define MAX_INPUT 1024

static void print_help(void) {
    printf("Supported commands:\n");
    printf("  CREATE TABLE name (col INT|TEXT, ...);\n");
    printf("  INSERT INTO name VALUES (v1, v2, ...);\n");
    printf("  SELECT * FROM name [WHERE col = value];\n");
    printf("  UPDATE name SET col = value WHERE col = value;\n");
    printf("  DELETE FROM name WHERE col = value;\n");
    printf("  .exit / .quit  - close the database and exit\n");
    printf("  .help          - show this help\n");
}

int main(int argc, char **argv) {
    const char *dbpath = (argc > 1) ? argv[1] : "database.db";

    Database *db = db_open(dbpath);
    if (!db) {
        fprintf(stderr, "Error: Database file could not be opened: %s\n", dbpath);
        return 1;
    }
    printf("SimpleDB (file: %s). Type .help for help.\n", dbpath);

    char line[MAX_INPUT];
    for (;;) {
        printf("SimpleDB> ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) break;   /* EOF / Ctrl-D */

        /* strip trailing newline */
        line[strcspn(line, "\n")] = '\0';

        if (strcmp(line, ".exit") == 0 || strcmp(line, ".quit") == 0) break;
        if (strcmp(line, ".help") == 0) { print_help(); continue; }
        if (line[0] == '\0') continue;
        if (line[0] == '.') {
            printf("Unknown command '%s'. Type .help for help.\n", line);
            continue;
        }

        TokenList tokens = lex(line);
        if (tokens.count > 0 && tokens.tokens[tokens.count - 1].type == TK_ERROR) {
            printf("Error: %s\n", tokens.tokens[tokens.count - 1].text);
            continue;
        }

        char errbuf[256];
        Query *q = parse(&tokens, errbuf, sizeof(errbuf));
        if (!q) {
            if (errbuf[0]) printf("Error: %s\n", errbuf);
            continue;
        }

        exec_query(db, q);
        free(q);
    }

    db_close(db);
    printf("Bye.\n");
    return 0;
}
