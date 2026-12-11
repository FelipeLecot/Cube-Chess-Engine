#include "tt.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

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

/* Empties the table. The table deliberately persists across performSearch calls
 * (that persistence is what makes a repeated search of the same position cheap), so a
 * test that needs a cold, reproducible search has to clear it first -- entries left by
 * an unrelated earlier search change move ordering and can change both node counts and
 * wall time by an order of magnitude. */
void clearTranspositionTable(void) {
    memset(TT_TABLE, 0, sizeof(TT_TABLE));
    memset(TT_OCCUPIED, 0, sizeof(TT_OCCUPIED));
}
