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
    /* History heuristic: per side-to-move x origin square index, a cutoff counter
     * that orders quiet moves (see search.c's moveScore/orderMoves). Zeroed per
     * performSearch call. */
    int history[2][BOARD_FACE_COUNT * 64];
} SearchContext;

typedef struct {
    Move bestMove;
    int evaluationCentipawns;
    long nodesSearched;
    long timeMs;
} SearchResult;

/* Decisive-result scoring, exposed for tests and for callers interpreting
 * evaluationCentipawns: a forced king capture still N plies away reports
 * MATE_SCORE - N (negated for the losing side), so any eval with abs >= MATE_BOUND
 * means "search sees a forced king capture." The name predates capture-the-king rules
 * (this engine used to declare a winner via checkmate) and is kept rather than renamed
 * throughout -- see search.c. */
#define MATE_SCORE 500000
#define MATE_BOUND (MATE_SCORE - 4096)

/* TT win/loss-score rebasing (see search.c): scores in the TT are stored node-relative
 * ("king capture in k from this position") while search works root-relative. Exposed
 * so the rebasing arithmetic is unit-testable without crafting transposing positions. */
int searchEvalToNodeRelative(int eval, int ply);
int searchEvalFromNodeRelative(int eval, int ply);

/* Iterative-deepening negamax alpha-beta search to `depth` plies (clamped to at least
 * 1). "Ply" here means one half-action (one piece move OR one layer turn -- see
 * board.h's moveOwed/turnOwed), not one full turn, since this engine's turn structure
 * doesn't alternate side to move every ply the way standard chess does -- see
 * search.c's negamax for the resulting, easy-to-get-wrong negation rule. */
SearchResult performSearch(const CubeBoard *board, int depth);

#endif
