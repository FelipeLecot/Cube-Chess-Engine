#include <stdbool.h>
#include <string.h>

#include "test_framework.h"
#include "../src/board.h"

static CubeBoard emptyBoardWhiteToMove(void) {
    return boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
}

void runBoardTests(void) {
    CubeBoard empty = emptyBoardWhiteToMove();
    TEST_ASSERT_EQ_STR(empty.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w",
        "empty board round-trips to the same canonical string");
    TEST_ASSERT(empty.sideToMove == COLOR_WHITE, "empty board side to move is white");
    TEST_ASSERT(!boardGetSquare(&empty, (Square){FACE_U, 0, 0}).occupied, "U a1 is empty");

    const char *withPieces =
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBQKBNR:"
        "rnbqkbnr/p^p^p^p^p^p^p^p^/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b";
    CubeBoard board = boardFromPosition(withPieces);
    TEST_ASSERT(board.sideToMove == COLOR_BLACK, "side to move parses as black");

    BoardSquare whiteKing = boardGetSquare(&board, (Square){FACE_F, 0, 4});
    TEST_ASSERT(whiteKing.occupied && whiteKing.type == PIECE_KING && whiteKing.color == COLOR_WHITE,
        "white king parsed on F e1");

    BoardSquare whitePawn = boardGetSquare(&board, (Square){FACE_F, 1, 0});
    TEST_ASSERT(whitePawn.occupied && whitePawn.type == PIECE_PAWN && whitePawn.color == COLOR_WHITE
        && whitePawn.facing == FACING_POS_ROW, "white pawn on F a2 faces +row");

    BoardSquare blackPawn = boardGetSquare(&board, (Square){FACE_B, 6, 0});
    TEST_ASSERT(blackPawn.occupied && blackPawn.type == PIECE_PAWN && blackPawn.color == COLOR_BLACK
        && blackPawn.facing == FACING_POS_ROW, "black pawn on B a7 faces +row");

    TEST_ASSERT_EQ_STR(board.position, withPieces, "populated board round-trips to the same canonical string");

    TEST_ASSERT(faceToChar(FACE_R) == 'R', "faceToChar R");
    TEST_ASSERT(faceFromChar('L') == FACE_L, "faceFromChar L");

    CubeBoard mutable = emptyBoardWhiteToMove();
    boardSetSquare(&mutable, (Square){FACE_F, 2, 2}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(boardGetSquare(&mutable, (Square){FACE_F, 2, 2}).occupied, "boardSetSquare places a piece");
    boardClearSquare(&mutable, (Square){FACE_F, 2, 2});
    TEST_ASSERT(!boardGetSquare(&mutable, (Square){FACE_F, 2, 2}).occupied, "boardClearSquare removes it");
    boardRefreshPosition(&mutable);
    TEST_ASSERT_EQ_STR(mutable.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w",
        "boardRefreshPosition re-derives the canonical string after direct mutation");
}
