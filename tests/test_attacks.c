#include "test_framework.h"
#include "../src/attacks.h"
#include "../src/board.h"

static CubeBoard emptyBoard(void) {
    return boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
}

void runAttacksTests(void) {
    // Rook attacks straight down the file, blocked by an intervening piece.
    CubeBoard rookBoard = emptyBoard();
    boardSetSquare(&rookBoard, (Square){FACE_F, 7, 4}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&rookBoard, (Square){FACE_F, 0, 4}, COLOR_BLACK),
        "a rook attacks straight down an empty file");
    TEST_ASSERT(!squareIsAttacked(&rookBoard, (Square){FACE_F, 0, 4}, COLOR_WHITE),
        "the rook does not count as a white attacker");
    boardSetSquare(&rookBoard, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(!squareIsAttacked(&rookBoard, (Square){FACE_F, 0, 4}, COLOR_BLACK),
        "a blocking piece stops the rook's attack");

    // Bishop attacks diagonally; queen counts for both ray families.
    CubeBoard bishopBoard = emptyBoard();
    boardSetSquare(&bishopBoard, (Square){FACE_F, 6, 6}, (BoardSquare){true, PIECE_BISHOP, COLOR_BLACK, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&bishopBoard, (Square){FACE_F, 2, 2}, COLOR_BLACK),
        "a bishop attacks along an empty diagonal");
    TEST_ASSERT(!squareIsAttacked(&bishopBoard, (Square){FACE_F, 2, 3}, COLOR_BLACK),
        "a bishop does not attack an off-diagonal square");

    CubeBoard queenBoard = emptyBoard();
    boardSetSquare(&queenBoard, (Square){FACE_F, 4, 4}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&queenBoard, (Square){FACE_F, 4, 0}, COLOR_WHITE),
        "a queen attacks orthogonally, like a rook");
    TEST_ASSERT(squareIsAttacked(&queenBoard, (Square){FACE_F, 0, 0}, COLOR_WHITE),
        "a queen attacks diagonally, like a bishop");

    // Knight and king attacks use fixed offsets, not rays.
    CubeBoard knightBoard = emptyBoard();
    boardSetSquare(&knightBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_BLACK, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&knightBoard, (Square){FACE_F, 5, 4}, COLOR_BLACK), "a knight attacks its L-shape offsets");
    TEST_ASSERT(!squareIsAttacked(&knightBoard, (Square){FACE_F, 4, 4}, COLOR_BLACK), "a knight does not attack an adjacent square");

    CubeBoard kingBoard = emptyBoard();
    boardSetSquare(&kingBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&kingBoard, (Square){FACE_F, 4, 4}, COLOR_WHITE), "a king attacks its 8 adjacent squares");
    TEST_ASSERT(!squareIsAttacked(&kingBoard, (Square){FACE_F, 5, 5}, COLOR_WHITE), "a king does not attack two squares away");

    // Pawn attacks are diagonal along its facing, independent of what's actually there.
    CubeBoard pawnBoard = emptyBoard();
    boardSetSquare(&pawnBoard, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(squareIsAttacked(&pawnBoard, (Square){FACE_F, 2, 3}, COLOR_WHITE), "a +row pawn attacks diagonally forward-left");
    TEST_ASSERT(squareIsAttacked(&pawnBoard, (Square){FACE_F, 2, 5}, COLOR_WHITE), "a +row pawn attacks diagonally forward-right");
    TEST_ASSERT(!squareIsAttacked(&pawnBoard, (Square){FACE_F, 2, 4}, COLOR_WHITE), "a pawn does not attack straight ahead");
    TEST_ASSERT(!squareIsAttacked(&pawnBoard, (Square){FACE_F, 0, 3}, COLOR_WHITE), "a pawn does not attack behind itself");

    // kingInCheck finds the right king and checks it against the opposing color only.
    CubeBoard checkBoard = emptyBoard();
    boardSetSquare(&checkBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&checkBoard, (Square){FACE_F, 7, 4}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    TEST_ASSERT(kingInCheck(&checkBoard, COLOR_WHITE), "white king is in check from the black rook");
    TEST_ASSERT(!kingInCheck(&checkBoard, COLOR_BLACK), "black has no king on the board, so it is not \"in check\"");

    boardSetSquare(&checkBoard, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_KNIGHT, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(!kingInCheck(&checkBoard, COLOR_WHITE), "a blocking piece resolves the check");
}
