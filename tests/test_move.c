#include <stdbool.h>

#include "test_framework.h"
#include "../src/move.h"

void runMoveTests(void) {
    char notation[16];
    moveEncodePieceMove((Square){FACE_F, 1, 4}, (Square){FACE_F, 3, 4}, notation);
    TEST_ASSERT_EQ_STR(notation, "Fe2e4", "encodes a face-prefixed from/to pair");

    Square from, to;
    bool ok = moveDecodePieceMove("Fe2e4", &from, &to);
    TEST_ASSERT(ok, "decodes a valid piece-move notation");
    TEST_ASSERT(from.face == FACE_F && from.row == 1 && from.col == 4, "decoded from-square");
    TEST_ASSERT(to.face == FACE_F && to.row == 3 && to.col == 4, "decoded to-square");

    TEST_ASSERT(!moveDecodePieceMove("U", &from, &to), "turn notation is not a valid piece-move notation");
    TEST_ASSERT(!moveDecodePieceMove("", &from, &to), "empty string is not a valid piece-move notation");
}
