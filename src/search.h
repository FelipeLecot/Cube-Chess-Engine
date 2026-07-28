#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "move.h"

/* Shape copied from Chess-Engine's SearchContext (nodesSearched/bestMove/maxDepth/
 * onDepthComplete callback) — reused as a pattern for the future iterative-deepening
 * search. TODO(rules-engine): performSearch() below returns a canned result; no real
 * search runs yet. */

typedef struct SearchContext {
    long nodesSearched;
    Move bestMove;
    int maxDepth;
    void (*onDepthComplete)(struct SearchContext *ctx, int depth);
} SearchContext;

typedef struct {
    Move bestMove;
    int evaluationCentipawns;
    long nodesSearched;
    long timeMs;
} SearchResult;

SearchResult performSearch(const CubeBoard *board, int depth);

#endif
