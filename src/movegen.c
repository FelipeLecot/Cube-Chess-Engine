#include "movegen.h"

#include "attacks.h"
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

int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves) {
    Move pseudo[MAX_LEGAL_MOVES];
    int n = generatePseudoLegalMoves(board, pseudo, MAX_LEGAL_MOVES);

    bool isSecondHalf = (board->moveOwed != board->turnOwed);
    if (!isSecondHalf) {
        int copyCount = n < maxMoves ? n : maxMoves;
        for (int i = 0; i < copyCount; i++) outMoves[i] = pseudo[i];
        return copyCount;
    }

    int kept = 0;
    for (int i = 0; i < n && kept < maxMoves; i++) {
        CubeBoard copy = *board;
        applyMoveToBoard(&copy, &pseudo[i]);
        if (!kingInCheck(&copy, board->sideToMove)) {
            outMoves[kept++] = pseudo[i];
        }
    }
    return kept;
}
