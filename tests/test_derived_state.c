#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/movegen.h"
#include "../src/move.h"
#include "../src/zobrist.h"

/* Cross-checks CubeBoard's incrementally maintained derived state (hash, material/pst
 * counters, king cache) against a from-scratch recompute after every step of a long
 * random walk through real legal moves -- both piece-move and layer-turn applications
 * are exercised, which is exactly where a missed maintenance point would show up. */
void runDerivedStateTests(void) {
    initZobrist();

    // The en-passant facing marker decides which pawn a capture removes, so positions
    // that differ only in it must hash apart.
    CubeBoard epNoFacing = boardFromPosition("8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3");
    CubeBoard epFacing = boardFromPosition("8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3v");
    TEST_ASSERT(epFacing.hash != epNoFacing.hash, "the en-passant facing is part of the hash");

    // The mock starting layout: white on F, black on B.
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P/RNBKQBNR:"
        "rnbkqbnr/pvpvpvpvpvpvpvpv/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQkq -");

    unsigned int seed = 12345;
    Move moves[MAX_LEGAL_MOVES];

    for (int step = 0; step < 400; step++) {
        int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);
        if (count == 0) break;

        seed = seed * 1103515245u + 12345u;
        Move chosen = moves[seed % (unsigned)count];

        applyMoveToBoard(&board, &chosen);

        // Recompute into a scratch copy and compare every maintained field.
        CubeBoard reference = board;
        boardRecomputeDerivedState(&reference);
        TEST_ASSERT(board.hash == reference.hash,
            "incrementally maintained hash matches the from-scratch rebuild");
        TEST_ASSERT(board.materialScore[0] == reference.materialScore[0]
            && board.materialScore[1] == reference.materialScore[1],
            "material counters match the from-scratch rebuild");
        TEST_ASSERT(board.pstScore[0] == reference.pstScore[0]
            && board.pstScore[1] == reference.pstScore[1],
            "piece-square counters match the from-scratch rebuild");
        TEST_ASSERT(board.hasKing[0] == reference.hasKing[0] && board.hasKing[1] == reference.hasKing[1],
            "king-presence flags match the from-scratch rebuild");
        if (board.hasKing[0]) {
            TEST_ASSERT(SQUARE_INDEX(board.kingSquare[0]) == SQUARE_INDEX(reference.kingSquare[0]),
                "white's cached king square matches");
        }
        if (board.hasKing[1]) {
            TEST_ASSERT(SQUARE_INDEX(board.kingSquare[1]) == SQUARE_INDEX(reference.kingSquare[1]),
                "black's cached king square matches");
        }
    }
}
