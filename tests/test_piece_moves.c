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
}
