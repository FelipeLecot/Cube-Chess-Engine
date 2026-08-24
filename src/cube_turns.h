#ifndef CUBE_TURNS_H
#define CUBE_TURNS_H

#include "board.h"
#include "face_axes.h"
#include "move.h"

int squareDepth(Square square, Axis axis);
Square rotateSquare(Square square, Axis axis, int quarterTurns);

/* Parses `notation` (e.g. "U", "L'", "D2", "M3", "E6'") and mutates `board` in place:
 * every square whose depth along the turn's axis equals the turn's single layer moves
 * to its rotated destination, and pawn `facing` rotates along with it. Every turn is
 * exactly one layer deep -- this is an 8-layers-per-axis board, not a 3x3 Rubik's
 * cube, so there is no combined/paired "middle slice" move. The two outer layers
 * (depth 0/7) keep their named letters (U/D/L/R/F/B); the six inner layers (depth
 * 1-6) are addressed by an axis letter (M = x, E = y, S = z) followed by a mandatory
 * depth digit, e.g. "M3" turns only depth 3 along the x axis. Ends with
 * boardRecomputeDerivedState (bulk mutation). Unrecognized notation (including wide
 * notation like "Rw", which is not supported -- single-layer turns only) leaves the
 * board unchanged. */
void applyTurn(CubeBoard *board, const char *notation);

/* The parsed form applyMoveToBoard calls directly -- no string parsing in the search
 * hot path. Same mutation and derived-state recompute as applyTurn. */
void applyTurnToBoard(CubeBoard *board, Axis axis, int layer, int quarterTurns);

/* Fills outMoves with all 72 syntactically valid turn notations (6 outer faces x
 * {1, ', 2} = 18, plus 3 inner axes x 6 depths x {1, ', 2} = 54), each with
 * kind == MOVE_KIND_LAYER_TURN (packed -- see move.h). Unconditional -- does not
 * depend on board state. Returns the number written (<= maxMoves). */
int enumerateTurns(Move *outMoves, int maxMoves);

#endif
