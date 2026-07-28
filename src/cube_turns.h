#ifndef CUBE_TURNS_H
#define CUBE_TURNS_H

#include "board.h"
#include "face_axes.h"
#include "move.h"

int squareDepth(Square square, Axis axis);
Square rotateSquare(Square square, Axis axis, int quarterTurns);

/* Parses `notation` (e.g. "U", "Rw", "L'", "D2", "M") and mutates `board` in place:
 * every square whose depth along the turn's axis is in the turn's layer set moves to
 * its rotated destination, and pawn `facing` rotates along with it. Calls
 * boardRefreshPosition internally. Unrecognized notation leaves the board unchanged. */
void applyTurn(CubeBoard *board, const char *notation);

/* Fills outMoves with all 45 syntactically valid turn notations (6 outer faces x
 * {plain, wide} x {1, ', 2} = 36, plus M/E/S x {1, ', 2} = 9), each with
 * kind == MOVE_KIND_LAYER_TURN. Unconditional -- does not depend on board state.
 * Returns the number written (<= maxMoves). */
int enumerateTurns(Move *outMoves, int maxMoves);

#endif
