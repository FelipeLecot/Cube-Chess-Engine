#include "test_framework.h"
#include "../src/board.h"
#include "../src/evaluation.h"

static CubeBoard emptyBoardWhiteToMove(void) {
    return boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
}

void runEvaluationTests(void) {
    // Material dominates: a lone extra pawn should give the side to move a clear edge.
    CubeBoard materialBoard = emptyBoardWhiteToMove();
    boardSetSquare(&materialBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(evaluatePosition(&materialBoard) > 50, "an extra pawn gives a clear material edge to the side to move");

    // Mobility: equal material on both sides (a queen + 3 pawns each), but black's
    // queen is boxed into a corner by its own pawns while white's sits in the open
    // (white's 3 pawns are placed off every one of the queen's ray lines, so they
    // don't affect its own mobility) -- the more mobile side should score higher
    // despite materially-identical armies.
    CubeBoard mobilityBoard = emptyBoardWhiteToMove();
    boardSetSquare(&mobilityBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_F, 7, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_F, 7, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_F, 7, 2}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_B, 0, 0}, (BoardSquare){true, PIECE_QUEEN, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_B, 0, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_B, 1, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&mobilityBoard, (Square){FACE_B, 1, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_POS_ROW});
    TEST_ASSERT(evaluatePosition(&mobilityBoard) > 0,
        "with materially-identical armies, the side whose queen is open and mobile scores higher "
        "than the side whose queen is boxed in by its own pawns");

    // King safety: same material (two kings, one black rook) in both boards -- only
    // whether the rook attacks a square next to the white king differs. The side to
    // move (white) should score noticeably worse when its own king is exposed.
    CubeBoard safeBoard = emptyBoardWhiteToMove();
    boardSetSquare(&safeBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&safeBoard, (Square){FACE_B, 7, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&safeBoard, (Square){FACE_F, 4, 4}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    int safeEval = evaluatePosition(&safeBoard);

    CubeBoard exposedBoard = emptyBoardWhiteToMove();
    boardSetSquare(&exposedBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&exposedBoard, (Square){FACE_B, 7, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    // Same column as F,0,1 -- one of the white king's 8 adjacent squares.
    boardSetSquare(&exposedBoard, (Square){FACE_F, 7, 1}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    int exposedEval = evaluatePosition(&exposedBoard);

    TEST_ASSERT(exposedEval < safeEval,
        "an attacker next to the white king scores worse for white than the same material with no such attack");
    TEST_ASSERT(safeEval - exposedEval >= 4,
        "the king-safety swing is a real, substantial penalty, not incidental noise from an unrelated term");
}
