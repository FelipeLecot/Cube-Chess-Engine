CC = gcc
# BOARD_SIZE (8 = classic 8x8x8 board, 6 = the 6x6x6 no-bishops variant) is baked in
# at compile time — one binary per size. Override on the command line (or via the
# Dockerfile's BOARD_SIZE build arg) to build the small-board engine:
#   make build BOARD_SIZE=6
BOARD_SIZE ?= 8
CFLAGS = -O2 -Wall -Wextra -std=c11 -DBOARD_SIZE=$(BOARD_SIZE) -Ivendor/cjson -Isrc
LDFLAGS = -lpthread

SRC = $(wildcard src/*.c) vendor/cjson/cJSON.c
BIN = bin/engine_server

CORE_SRC = $(filter-out src/main.c src/httpserver.c src/config.c, $(wildcard src/*.c)) vendor/cjson/cJSON.c
TEST_SRC = $(wildcard tests/*.c)
TEST_BIN = bin/test_runner

.PHONY: build run clean test

build: $(BIN)

$(BIN): $(SRC)
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(BIN) $(SRC) $(LDFLAGS)

run: build
	./$(BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(CORE_SRC) $(TEST_SRC)
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(TEST_BIN) $(CORE_SRC) $(TEST_SRC)

clean:
	rm -rf bin
