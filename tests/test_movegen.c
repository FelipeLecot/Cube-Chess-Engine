#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/movegen.h"

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (strcmp(moves[i].notation, notation) == 0) return true;
    }
    return false;
}

void runMovegenTests(void) {
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBQKBNR:"
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);

    TEST_ASSERT(count > 45, "a real starting-ish position has more than just the 45 turn moves");
    TEST_ASSERT(hasMoveTo(moves, count, "U"), "generateLegalMoves includes turn notations");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "generateLegalMoves includes pseudo-legal piece moves");

    int fitCount = generateLegalMoves(&board, moves, 3);
    TEST_ASSERT_EQ_INT(fitCount, 3, "generateLegalMoves respects maxMoves");
}
