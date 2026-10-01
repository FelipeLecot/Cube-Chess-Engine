#include <stdbool.h>
#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/piece_moves.h"

static CubeBoard emptyBoardWhiteToMove(void) {
    return boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
}

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (testMoveIs(&moves[i], notation)) return true;
    }
    return false;
}

void runPieceMovesTests(void) {
    Move moves[64];

    // Under-promotion: a pawn push landing on its face's far edge emits all FOUR
    // promotion variants (q/r/b/n suffixes), not just the historical auto-queen.
    CubeBoard board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 6, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    int count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7a8q"), "promotion push generates the queen variant");
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7a8r"), "promotion push generates the rook variant");
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7a8b"), "promotion push generates the bishop variant");
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7a8n"), "promotion push generates the knight variant");
    TEST_ASSERT_EQ_INT(count, 4, "the promoting pawn's only move shape is the four promotion variants");

    // Promotion CAPTURES emit four variants too.
    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 6, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 7, 1}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7b8q"), "promotion capture generates the queen variant");
    TEST_ASSERT(hasMoveTo(moves, count, "Fa7b8n"), "promotion capture generates the knight variant");

    // A pawn one step short of the far edge still generates a plain single move.
    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 5, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fa6a7") && !hasMoveTo(moves, count, "Fa6a7q"),
        "non-promoting pawn pushes carry no promotion suffix");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT_EQ_INT(count, 8, "knight in the middle of an empty face has 8 moves");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 3, 6}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 6, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fd4f4"), "rook can slide up to (not onto) its own blocking piece");
    TEST_ASSERT(!hasMoveTo(moves, count, "Fd4g4"), "rook cannot capture its own piece");
    TEST_ASSERT(hasMoveTo(moves, count, "Fd4d7"), "rook can capture an enemy piece blocking its ray");
    TEST_ASSERT(!hasMoveTo(moves, count, "Fd4d8"), "rook cannot pass through a captured square");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 2, 5}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "pawn pushes forward into an empty square");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2f3"), "pawn captures diagonally onto an enemy piece");
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe2d3"), "pawn does not capture an empty diagonal square");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT_EQ_INT(count, 3, "king in the corner of a face has exactly 3 moves");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_B, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT_EQ_INT(count, 8, "generatePieceMoves only generates moves for sideToMove's own color");

    // Pawn double-step, from the facing-relative home square only, both squares empty.
    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "pawn on its home square can push one");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e4"), "pawn on its home square can push two");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 2, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe3e4"), "pawn off its home square can still push one");
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe3e5"), "pawn off its home square cannot push two");

    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "pawn on its home square can still push one if only the far square is blocked");
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe2e4"), "pawn cannot double-step onto an occupied square");

    // En passant: a pawn generates a capture onto the (empty) en-passant target square.
    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 4, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    board.hasEnPassantTarget = true;
    board.enPassantTarget = (Square){FACE_F, 5, 5};
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe5f6"), "pawn generates an en-passant capture onto the empty target square");

    board.hasEnPassantTarget = false;
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe5f6"), "with no en-passant target, the same empty diagonal is not a move");

    // Castling: generated when rights are set and the path is clear. Under
    // capture-the-king rules, check no longer blocks castling at all (see
    // piece_moves.c's generateCastlingMoves) -- unlike standard chess, it's legal to
    // castle out of, through, or into an attacked square.
    board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    board.castling.whiteKingside = true;
    board.castling.whiteQueenside = true;
    count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe1g1"), "kingside castling is generated with clear path and rights");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe1c1"), "queenside castling is generated with clear path and rights");

    CubeBoard noRights = board;
    noRights.castling.whiteKingside = false;
    noRights.castling.whiteQueenside = false;
    count = generatePieceMoves(&noRights, COLOR_WHITE, moves, 64);
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe1g1") && !hasMoveTo(moves, count, "Fe1c1"),
        "castling is withheld once rights are gone, even with a clear, unattacked path");

    CubeBoard blockedPath = board;
    boardSetSquare(&blockedPath, (Square){FACE_F, 0, 5}, (BoardSquare){true, PIECE_BISHOP, COLOR_WHITE, FACING_POS_ROW});
    count = generatePieceMoves(&blockedPath, COLOR_WHITE, moves, 64);
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe1g1"), "kingside castling is withheld when a piece blocks the path");

    CubeBoard attackedTransit = board;
    boardSetSquare(&attackedTransit, (Square){FACE_F, 7, 5}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    count = generatePieceMoves(&attackedTransit, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe1g1"),
        "kingside castling is legal even though the king's transit square is attacked (capture-the-king rules)");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe1c1"), "queenside castling is unaffected either way");

    // Castling now keys off the per-piece moved flag and current geometry, not the home
    // squares: the same shape castles from a scattered row, but never with a moved rook.
    CubeBoard scattered = emptyBoardWhiteToMove();
    boardSetSquare(&scattered, (Square){FACE_F, 2, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&scattered, (Square){FACE_F, 2, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    scattered.castling.whiteKingside = true;
    count = generatePieceMoves(&scattered, COLOR_WHITE, moves, 64);
    TEST_ASSERT(hasMoveTo(moves, count, "Fe3g3"),
        "an unmoved king and rook castle from a scattered row, not just the home squares");

    CubeBoard movedRook = scattered;
    BoardSquare markedRook = boardGetSquare(&movedRook, (Square){FACE_F, 2, 7});
    squareSetMoved(&markedRook, true);
    boardSetSquare(&movedRook, (Square){FACE_F, 2, 7}, markedRook);
    count = generatePieceMoves(&movedRook, COLOR_WHITE, moves, 64);
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe3g3"),
        "a rook that has actually moved can never be a castling partner");

    CubeBoard movedKing = scattered;
    BoardSquare markedKing = boardGetSquare(&movedKing, (Square){FACE_F, 2, 4});
    squareSetMoved(&markedKing, true);
    boardSetSquare(&movedKing, (Square){FACE_F, 2, 4}, markedKing);
    count = generatePieceMoves(&movedKing, COLOR_WHITE, moves, 64);
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe3g3"),
        "a king that has actually moved can never castle");
}
