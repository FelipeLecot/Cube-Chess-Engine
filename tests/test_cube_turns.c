#include <stdbool.h>
#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/face_axes.h"
#include "../src/cube_turns.h"
#include "../src/move.h"

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (strcmp(moves[i].notation, notation) == 0) return true;
    }
    return false;
}

void runCubeTurnsTests(void) {
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_U, row, col}, AXIS_Y), 7, "U is always depth 7 along y");
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_D, row, col}, AXIS_Y), 0, "D is always depth 0 along y");
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_R, row, col}, AXIS_X), 7, "R is always depth 7 along x");
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_L, row, col}, AXIS_X), 0, "L is always depth 0 along x");
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_F, row, col}, AXIS_Z), 7, "F is always depth 7 along z");
            TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_B, row, col}, AXIS_Z), 0, "B is always depth 0 along z");
        }
    }
    TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_U, 0, 5}, AXIS_X), 5, "U varies by col along x");
    TEST_ASSERT_EQ_INT(squareDepth((Square){FACE_F, 0, 5}, AXIS_X), 5, "F varies by col along x");

    Face allFaces[6] = { FACE_U, FACE_D, FACE_F, FACE_B, FACE_L, FACE_R };
    Axis allAxes[3] = { AXIS_X, AXIS_Y, AXIS_Z };

    for (int f = 0; f < 6; f++) {
        for (int a = 0; a < 3; a++) {
            Square square = { allFaces[f], 2, 5 };

            Square current = square;
            for (int i = 0; i < 4; i++) current = rotateSquare(current, allAxes[a], 1);
            TEST_ASSERT(current.face == square.face && current.row == square.row && current.col == square.col,
                        "four sequential quarter turns compose to the identity");

            Square direct = rotateSquare(square, allAxes[a], 4);
            TEST_ASSERT(direct.face == square.face && direct.row == square.row && direct.col == square.col,
                        "a single call with quarterTurns=4 is the identity");
        }
    }

    for (int a = 0; a < 3; a++) {
        bool seen[6][8][8];
        memset(seen, 0, sizeof(seen));
        int total = 0;
        for (int f = 0; f < 6; f++) {
            for (int row = 0; row < 8; row++) {
                for (int col = 0; col < 8; col++) {
                    Square result = rotateSquare((Square){allFaces[f], row, col}, allAxes[a], 1);
                    TEST_ASSERT(result.row >= 0 && result.row < 8 && result.col >= 0 && result.col < 8,
                                "rotated square stays within board bounds");
                    TEST_ASSERT(!seen[result.face][result.row][result.col],
                                "rotateSquare is a bijection (no destination hit twice)");
                    seen[result.face][result.row][result.col] = true;
                    total++;
                }
            }
        }
        TEST_ASSERT_EQ_INT(total, 384, "every one of the 384 squares was rotated");
    }

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            Square result = rotateSquare((Square){FACE_U, row, col}, AXIS_Y, 1);
            TEST_ASSERT(result.face == FACE_U, "rotating U about its own normal axis never migrates off U");
        }
    }

    Move turns[64];
    int turnCount = enumerateTurns(turns, 64);
    TEST_ASSERT_EQ_INT(turnCount, 45, "enumerateTurns produces all 45 valid notations");
    for (int i = 0; i < turnCount; i++) {
        TEST_ASSERT(turns[i].kind == MOVE_KIND_LAYER_TURN, "every enumerated turn has kind layer-turn");
    }
    TEST_ASSERT(hasMoveTo(turns, turnCount, "U"), "enumerateTurns includes U");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "Uw"), "enumerateTurns includes Uw");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "U'"), "enumerateTurns includes U'");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "U2"), "enumerateTurns includes U2");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M"), "enumerateTurns includes M");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M'"), "enumerateTurns includes M'");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "Mw"), "slice moves have no wide variant");

    CubeBoard layerBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&layerBoard, (Square){FACE_U, 0, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&layerBoard, (Square){FACE_D, 0, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    applyTurn(&layerBoard, "U");
    TEST_ASSERT(!boardGetSquare(&layerBoard, (Square){FACE_U, 0, 0}).occupied,
                "the U-layer piece moved away from its original square");
    TEST_ASSERT(boardGetSquare(&layerBoard, (Square){FACE_D, 0, 0}).occupied,
                "the D piece is untouched by a U turn");

    CubeBoard facingBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&facingBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    applyTurn(&facingBoard, "F");
    BoardSquare rotatedPawn = boardGetSquare(&facingBoard, (Square){FACE_F, 3, 4});
    TEST_ASSERT(rotatedPawn.occupied && rotatedPawn.type == PIECE_PAWN,
                "pawn carried by an F turn lands on F row3 col4");
    TEST_ASSERT(rotatedPawn.facing == FACING_NEG_COL,
                "pawn facing rotates from +row to -col under a 90-degree F turn");
}
