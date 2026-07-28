CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c11 -Ivendor/cjson -Isrc
LDFLAGS = -lpthread

SRC = $(wildcard src/*.c) vendor/cjson/cJSON.c
BIN = bin/engine_server

.PHONY: build run clean

build: $(BIN)

$(BIN): $(SRC)
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(BIN) $(SRC) $(LDFLAGS)

run: build
	./$(BIN)

clean:
	rm -rf bin
