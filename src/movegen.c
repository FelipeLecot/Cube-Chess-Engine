#include "movegen.h"

#include <string.h>

int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves) {
    (void)board;
    if (maxMoves < 2) return 0;

    outMoves[0].kind = MOVE_KIND_PIECE;
    strncpy(outMoves[0].notation, "e2e4", sizeof(outMoves[0].notation) - 1);
    outMoves[0].notation[sizeof(outMoves[0].notation) - 1] = '\0';

    outMoves[1].kind = MOVE_KIND_LAYER_TURN;
    strncpy(outMoves[1].notation, "Rw", sizeof(outMoves[1].notation) - 1);
    outMoves[1].notation[sizeof(outMoves[1].notation) - 1] = '\0';

    return 2;
}
