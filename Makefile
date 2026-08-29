CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -g
INCLUDE = -Iinclude
SRC     = src/main.c src/lexer.c src/parser.c src/storage.c src/table.c src/executor.c src/database.c
OBJ     = $(SRC:.c=.o)
TARGET  = mydb
TESTDB  = /tmp/mydb_test.db

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDE) -c -o $@ $<

$(OBJ): include/*.h

test: $(TARGET)
	@bash tests/run_tests.sh "./$(TARGET)" "$(TESTDB)"

clean:
	rm -f $(OBJ) $(TARGET)
