CC = gcc
# BOARD_SIZE (8 = classic 8x8x8 board; 2..7 = the other cube variants) is baked in
# at compile time — one binary per size. Override on the command line to build
# another size:
#   make smoke BOARD_SIZE=6
BOARD_SIZE ?= 8
CFLAGS = -O2 -Wall -Wextra -std=c11 -DBOARD_SIZE=$(BOARD_SIZE) -Isrc

CORE_SRC = $(wildcard src/*.c)
TEST_SRC = $(wildcard tests/*.c)
TEST_BIN = bin/test_runner
SMOKE_BIN = bin/smoke$(BOARD_SIZE)

.PHONY: clean test smoke smoke-all

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(CORE_SRC) $(TEST_SRC)
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(TEST_BIN) $(CORE_SRC) $(TEST_SRC)

# Start-position smoke test for one non-8 board size (smoke.c only; BOARD_SIZE 8 is
# covered by make test). Always names the output after the size so a run for one size
# never overwrites another's binary.
smoke: $(SMOKE_BIN)
	./$(SMOKE_BIN)

$(SMOKE_BIN): $(CORE_SRC) smoke.c
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(SMOKE_BIN) $(CORE_SRC) smoke.c

# Every size in one pass: the test runner at 8, then smoke 3..8. What CI runs.
smoke-all:
	$(MAKE) clean
	$(MAKE) test
	for size in 3 4 5 6 7 8; do $(MAKE) smoke BOARD_SIZE=$$size || exit 1; done

clean:
	rm -rf bin
