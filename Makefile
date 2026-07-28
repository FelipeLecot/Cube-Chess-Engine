CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c11 -Ivendor/cjson -Isrc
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
