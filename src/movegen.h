#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"
#include "move.h"

/* TODO(rules-engine): always returns a canned two-move list (one piece move, one layer
 * turn) so /legal-moves has something contract-shaped to return. Real legal move
 * generation across a 6-face cube (including layer turns) is future design work. */
int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

#endif
