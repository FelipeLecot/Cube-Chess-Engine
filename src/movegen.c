#include "movegen.h"

#include "cube_turns.h"
#include "move.h"
#include "piece_moves.h"

int generatePseudoLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves) {
    int count = 0;
    if (board->moveOwed) {
        count += generatePieceMoves(board, board->sideToMove, outMoves, maxMoves);
    }
    if (board->turnOwed) {
        count += enumerateTurns(outMoves + count, maxMoves - count);
    }
    return count;
}

/* Capture-the-king rules (see docs/engine-contract.md): leaving, or moving into,
 * check is legal -- it's simply risky, since the opponent can capture the king on
 * their next half-action and win outright (see search.c's hasKing terminal check and
 * engine_ops.c's addGameOverField). So every pseudo-legal move IS a legal move; there
 * is no self-check filtering here at all. This used to filter out any turn-completing
 * half-action that left the mover's own king in check -- removed along with the
 * "checkmate never actually triggers because a layer turn almost always has an
 * escape" problem that filtering caused. attacks.h's kingInCheck/squareIsAttacked
 * still exist and still matter -- just as informational queries (an `inCheck` flag
 * for callers, and a term in evaluation.c's king-safety scoring) rather than a
 * legality gate. */
int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves) {
    return generatePseudoLegalMoves(board, outMoves, maxMoves);
}
