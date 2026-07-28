#include "movegen.h"

#include "cube_turns.h"
#include "piece_moves.h"

int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves) {
    int count = generatePieceMoves(board, board->sideToMove, outMoves, maxMoves);
    count += enumerateTurns(outMoves + count, maxMoves - count);
    return count;
}
