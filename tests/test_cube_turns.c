#include <stdbool.h>
#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/face_axes.h"
#include "../src/cube_turns.h"
#include "../src/move.h"

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (testMoveIs(&moves[i], notation)) return true;
    }
    return false;
}

static const Move *findMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (testMoveIs(&moves[i], notation)) return &moves[i];
    }
    return NULL;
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

    Move turns[128];
    int turnCount = enumerateTurns(turns, 128);
    TEST_ASSERT_EQ_INT(turnCount, 48, "enumerateTurns produces all 48 valid notations (no 180s)");
    for (int i = 0; i < turnCount; i++) {
        TEST_ASSERT(turns[i].kind == MOVE_KIND_LAYER_TURN, "every enumerated turn has kind layer-turn");
    }
    TEST_ASSERT(hasMoveTo(turns, turnCount, "U"), "enumerateTurns includes U");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "Uw"), "wide turns are not supported");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "U'"), "enumerateTurns includes U'");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "U2"), "180-degree turns are not a move -- never enumerated");
    // Every inner layer (1-6) turns independently -- there is no combined/paired
    // "middle slice" move on this 8-layers-per-axis board, unlike a 3x3 Rubik's cube.
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "M"), "a bare M with no depth digit is not valid");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M1"), "enumerateTurns includes M1");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M2"), "enumerateTurns includes M2");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M3"), "enumerateTurns includes M3");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M4"), "enumerateTurns includes M4");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M5"), "enumerateTurns includes M5");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M6"), "enumerateTurns includes M6");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M3'"), "enumerateTurns includes M3'");
    TEST_ASSERT(hasMoveTo(turns, turnCount, "M3'"), "enumerateTurns includes M3 CCW");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "M7"), "depth digit is capped at 6 -- 7 is not a valid inner layer");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "M0"), "depth digit is at least 1 -- 0 is the outer layer (L), not inner");
    TEST_ASSERT(!hasMoveTo(turns, turnCount, "Mw"), "slice moves have no wide variant");

    // Regression: each outer-face notation must name the face whose axis it turns.
    // A swapped OUTER_LETTERS table used to encode U/D turns as "R"/"L" and vice
    // versa -- the client then cached a legal turn under the wrong letter and sent a
    // physically different turn than the engine applied, desyncing the game. The
    // string-presence asserts above can't catch this (a mislabeled R still satisfies
    // hasMoveTo(..., "U")), so assert the axis/layer behind each letter directly.
    const Move *uMove = findMoveTo(turns, turnCount, "U");
    TEST_ASSERT(uMove && moveTurnAxis(uMove) == AXIS_Y && moveTurnLayer(uMove) == BOARD_SIZE - 1,
                "U notation turns the y-axis outer layer");
    const Move *dMove = findMoveTo(turns, turnCount, "D");
    TEST_ASSERT(dMove && moveTurnAxis(dMove) == AXIS_Y && moveTurnLayer(dMove) == 0,
                "D notation turns the y-axis layer 0");
    const Move *rMove = findMoveTo(turns, turnCount, "R");
    TEST_ASSERT(rMove && moveTurnAxis(rMove) == AXIS_X && moveTurnLayer(rMove) == BOARD_SIZE - 1,
                "R notation turns the x-axis outer layer");
    const Move *lMove = findMoveTo(turns, turnCount, "L");
    TEST_ASSERT(lMove && moveTurnAxis(lMove) == AXIS_X && moveTurnLayer(lMove) == 0,
                "L notation turns the x-axis layer 0");
    const Move *fMove = findMoveTo(turns, turnCount, "F");
    TEST_ASSERT(fMove && moveTurnAxis(fMove) == AXIS_Z && moveTurnLayer(fMove) == BOARD_SIZE - 1,
                "F notation turns the z-axis outer layer");
    const Move *bMove = findMoveTo(turns, turnCount, "B");
    TEST_ASSERT(bMove && moveTurnAxis(bMove) == AXIS_Z && moveTurnLayer(bMove) == 0,
                "B notation turns the z-axis layer 0");

    CubeBoard layerBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&layerBoard, (Square){FACE_U, 0, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&layerBoard, (Square){FACE_D, 0, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    applyTurn(&layerBoard, "U2");
    TEST_ASSERT(boardGetSquare(&layerBoard, (Square){FACE_U, 0, 0}).occupied,
                "a 180-degree turn is not a legal move -- applyTurn(\"U2\") leaves the board unchanged");
    applyTurn(&layerBoard, "U");
    TEST_ASSERT(!boardGetSquare(&layerBoard, (Square){FACE_U, 0, 0}).occupied,
                "the U-layer piece moved away from its original square");
    TEST_ASSERT(boardGetSquare(&layerBoard, (Square){FACE_D, 0, 0}).occupied,
                "the D piece is untouched by a U turn");

    // Regression: an inner-layer turn must move only its own single depth, never the
    // neighboring depth too (the old paired-slice behavior this replaces).
    CubeBoard innerLayerBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&innerLayerBoard, (Square){FACE_U, 0, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW}); // x-depth 3
    boardSetSquare(&innerLayerBoard, (Square){FACE_U, 0, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW}); // x-depth 4
    applyTurn(&innerLayerBoard, "M3");
    TEST_ASSERT(!boardGetSquare(&innerLayerBoard, (Square){FACE_U, 0, 3}).occupied,
                "the M3 piece moved away from its original square");
    TEST_ASSERT(boardGetSquare(&innerLayerBoard, (Square){FACE_U, 0, 4}).occupied,
                "the depth-4 piece is untouched by an M3 turn -- only its own layer moves");

    CubeBoard facingBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&facingBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    applyTurn(&facingBoard, "F");
    // F sits on the positive-z side of its axis, so bare "F" (WCA-clockwise viewed
    // from F's own face) is the inverse of the raw +1 world-axis rotation -- see
    // cube_turns.c's outerFaceDir. row3/col3 -> row4/col3, facing +row -> +col.
    BoardSquare rotatedPawn = boardGetSquare(&facingBoard, (Square){FACE_F, 4, 3});
    TEST_ASSERT(rotatedPawn.occupied && rotatedPawn.type == PIECE_PAWN,
                "pawn carried by an F turn lands on F row4 col3");
    TEST_ASSERT(rotatedPawn.facing == FACING_POS_COL,
                "pawn facing rotates from +row to +col under a 90-degree F turn");
}
