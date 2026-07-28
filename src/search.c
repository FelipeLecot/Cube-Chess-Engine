#include "search.h"

#include "evaluation.h"
#include "move.h"
#include "movegen.h"

/* TODO(rules-engine): still not real search -- no minimax/alpha-beta, no use of
 * SearchContext/TTEntry. This just picks generateLegalMoves()'s first result so
 * /analyze never reports a "best move" that isn't actually legal in the position it
 * was asked about, now that movegen is real. */
SearchResult performSearch(const CubeBoard *board, int depth) {
    SearchResult result;

    Move legalMoves[MAX_LEGAL_MOVES];
    int moveCount = generateLegalMoves(board, legalMoves, MAX_LEGAL_MOVES);
    if (moveCount > 0) {
        result.bestMove = legalMoves[0];
    } else {
        result.bestMove.kind = MOVE_KIND_PIECE;
        result.bestMove.notation[0] = '\0';
    }

    result.evaluationCentipawns = evaluatePosition(board);
    result.nodesSearched = moveCount > 0 ? 1 : 0;
    result.timeMs = 0;
    (void)depth;
    return result;
}
