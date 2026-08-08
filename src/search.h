#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "move.h"

/* Shape copied from Chess-Engine's SearchContext (nodesSearched/bestMove/maxDepth/
 * onDepthComplete callback), now actually driving iterative-deepening negamax
 * alpha-beta search (see search.c) rather than sitting unused. */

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

/* Iterative-deepening negamax alpha-beta search to `depth` plies (clamped to at least
 * 1). "Ply" here means one half-action (one piece move OR one layer turn -- see
 * board.h's moveOwed/turnOwed), not one full turn, since this engine's turn structure
 * doesn't alternate side to move every ply the way standard chess does -- see
 * search.c's negamax for the resulting, easy-to-get-wrong negation rule. */
SearchResult performSearch(const CubeBoard *board, int depth);

#endif
