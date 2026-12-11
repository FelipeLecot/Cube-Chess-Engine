#ifndef TT_H
#define TT_H

#include <stdint.h>

#include "move.h"

/* Zobrist-keyed transposition table (shape and fixed-size direct-mapped-array
 * approach both mirror Chess-Engine's tt.h -- same trade-off: no collision handling,
 * a colliding entry just overwrites the old one at that index). */

typedef enum {
    NODE_EXACT,
    NODE_LOWER,
    NODE_UPPER
} NodeType;

typedef struct {
    uint64_t zobristKey;
    int depth;
    int eval;
    NodeType nodeType;
    Move bestMove;
} TTEntry;

/* Returns nonzero and fills *out on a hit (the stored key matches exactly -- direct-
 * mapped, so an index match alone isn't enough); returns 0 on a miss. */
int retrieveTranspositionEntry(uint64_t zobristKey, TTEntry *out);
void storeTranspositionEntry(const TTEntry *entry);

/* Empties the table (see tt.c). Tests that need a cold, reproducible search call
 * this; the engine itself never does -- persistence across searches is intentional. */
void clearTranspositionTable(void);

#endif
