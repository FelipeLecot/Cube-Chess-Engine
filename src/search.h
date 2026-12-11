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
    int history[2][BOARD_FACE_COUNT * BOARD_SQUARES];
    /* Killer moves: two quiet moves per ply that recently caused beta cutoffs at
     * this same ply. The ~72 layer turns (see cube_turns.c's enumerateTurns) get
     * ~zero ordering signal from the history table (no captures among them, table
     * starts empty per call), and the turn-only half of the search tree was measured
     * at ~8x slower depth-3 searches without them. */
    Move killers[24][2];
    /* Optional wall-clock budget (milliseconds; 0 = unlimited). Once armed, negamax
     * sets `aborted` when the deadline passes; performSearch then discards the
     * in-flight iteration and keeps the last completed one's move/eval. Abort checks
     * sample the clock every few thousand nodes so the syscall isn't per-node. */
    long long timeBudgetMs;
    long long deadlineMs;
    bool abortAllowed;
    bool aborted;
} SearchContext;

typedef struct {
    Move bestMove;
    int evaluationCentipawns;
    /* The last FULLY-COMPLETED iterative-deepening depth. Equal to the requested
     * depth when the search ran to completion; lower when a wall-clock budget cut the
     * final iteration short. Callers that need a trustworthy answer (puzzle
     * verification) must compare this against the depth they requested -- the
     * requested depth is echoed separately by engine_ops.c and says nothing about
     * whether the search actually finished it. */
    int completedDepth;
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

/* Hard safety cap on iterative-deepening depth. A request's `depth` is caller-supplied
 * and every negamax frame keeps several KB on the stack, so an unbounded value recursed
 * until the stack overflowed (native segfault / WASM out-of-bounds). maxTimeMs is still
 * the optional soft budget; this is the backstop that makes an absurd depth harmless. */
#define MAX_SEARCH_DEPTH 64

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

/* Same search with a wall-clock budget: stops starting new deepening iterations once
 * maxTimeMs is exceeded (and aborts an in-flight one), keeping the last COMPLETED
 * iteration's bestMove/eval -- so the caller always gets a real, legal move even with
 * a tiny budget. maxTimeMs <= 0 means unlimited (performSearch calls this with 0).
 * Result timeMs still reports total elapsed, budgeted or not. */
SearchResult performSearchWithTime(const CubeBoard *board, int depth, long maxTimeMs);

/* Request that the current search stop after the iteration in flight. The
 * first deepening iteration always completes, so the caller still gets a
 * legal move. Safe to call from another thread (the flag is volatile). */
void searchRequestStop(void);

#endif
