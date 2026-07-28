#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"
#include "move.h"

#define MAX_LEGAL_MOVES 256

/* Pseudo-legal piece moves for board->sideToMove, plus every syntactically valid
 * layer-turn notation (see piece_moves.h and cube_turns.h's enumerateTurns).
 * Returns the number of moves written (<= maxMoves). */
int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

#endif
