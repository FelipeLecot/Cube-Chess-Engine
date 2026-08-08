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
        if (strcmp(moves[i].notation, notation) == 0) return true;
    }
    return false;
}

void runPieceMovesTests(void) {
    Move moves[64];

    CubeBoard board = emptyBoardWhiteToMove();
    boardSetSquare(&board, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_WHITE, FACING_POS_ROW});
    int count = generatePieceMoves(&board, COLOR_WHITE, moves, 64);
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

    // Castling: generated when rights are set, the path is clear, and the king's path
    // is unattacked; withheld when any of those fail.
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
    TEST_ASSERT(!hasMoveTo(moves, count, "Fe1g1"),
        "kingside castling is withheld when the king's transit square is attacked");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe1c1"), "queenside castling is unaffected by an attack on the kingside path");
}
