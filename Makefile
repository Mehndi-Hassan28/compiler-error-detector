CC      = gcc
FLEX    = flex
BISON   = bison

CFLAGS  = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -O2 -Isrc -I$(BUILD)
BFLAGS  = -d -Wall -Werror=conflicts-sr -Werror=conflicts-rr

SRC     = src
BUILD   = build
TARGET  = $(BUILD)/compiler

PARSER_C = $(BUILD)/parser.tab.c
PARSER_H = $(BUILD)/parser.tab.h
LEXER_C  = $(BUILD)/lex.yy.c

SOURCES = $(PARSER_C) $(LEXER_C) $(SRC)/diagnostics.c $(SRC)/main.c

.PHONY: all rebuild test clean

all: $(TARGET)

$(BUILD):
	mkdir -p $(BUILD)

$(PARSER_C) $(PARSER_H): $(SRC)/parser.y | $(BUILD)
	$(BISON) $(BFLAGS) -o $(PARSER_C) $(SRC)/parser.y

$(LEXER_C): $(SRC)/lexer.l $(PARSER_H) | $(BUILD)
	$(FLEX) -o $(LEXER_C) $(SRC)/lexer.l

$(TARGET): $(SOURCES) $(SRC)/diagnostics.h | $(BUILD)
	$(CC) $(CFLAGS) -o $(TARGET) $(SOURCES)

rebuild: clean all

test: $(TARGET)
	bash tests/run_tests.sh $(TARGET)

clean:
	rm -rf $(BUILD)
