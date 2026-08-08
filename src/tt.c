#include "tt.h"

#include <stdbool.h>
#include <stddef.h>

#define TT_SIZE 100000

static TTEntry TT_TABLE[TT_SIZE];
static bool TT_OCCUPIED[TT_SIZE];

int retrieveTranspositionEntry(uint64_t zobristKey, TTEntry *out) {
    size_t index = (size_t)(zobristKey % TT_SIZE);
    if (!TT_OCCUPIED[index] || TT_TABLE[index].zobristKey != zobristKey) return 0;
    *out = TT_TABLE[index];
    return 1;
}

void storeTranspositionEntry(const TTEntry *entry) {
    size_t index = (size_t)(entry->zobristKey % TT_SIZE);
    TT_TABLE[index] = *entry;
    TT_OCCUPIED[index] = true;
}
