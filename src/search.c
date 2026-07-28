#include "search.h"

#include <string.h>

#include "evaluation.h"

SearchResult performSearch(const CubeBoard *board, int depth) {
    SearchResult result;
    result.bestMove.kind = MOVE_KIND_PIECE;
    strncpy(result.bestMove.notation, "e2e4", sizeof(result.bestMove.notation) - 1);
    result.bestMove.notation[sizeof(result.bestMove.notation) - 1] = '\0';
    result.evaluationCentipawns = evaluatePosition(board);
    result.nodesSearched = 0;
    result.timeMs = 0;
    (void)depth;
    return result;
}
