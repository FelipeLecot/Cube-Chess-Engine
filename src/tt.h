#ifndef TT_H
#define TT_H

#include <stdint.h>

#include "move.h"

/* Shape copied from Chess-Engine's tt.h (Zobrist-keyed transposition table with
 * EXACT/LOWER/UPPER bound entries) — reused as a pattern, not yet backed by a real
 * hash table or real search. TODO(rules-engine). */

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

/* TODO(rules-engine): always misses; no table is allocated yet. */
int retrieveTranspositionEntry(uint64_t zobristKey, TTEntry *out);
void storeTranspositionEntry(const TTEntry *entry);

#endif
