#ifndef CUBE_TURNS_H
#define CUBE_TURNS_H

#include "board.h"
#include "face_axes.h"
#include "move.h"

int squareDepth(Square square, Axis axis);
Square rotateSquare(Square square, Axis axis, int quarterTurns);

/* Real-cube-notation direction correction shared with move.c's moveToNotation (the
 * inverse direction of parseTurnNotation's application) -- see cube_turns.c's
 * outerFaceDir/innerAxisDir for the full explanation. */
int outerFaceDir(int layer);
int innerAxisDir(Axis axis);

/* Parses `notation` (e.g. "U", "L'", "M3", "E6'") and mutates `board` in place:
 * every square whose depth along the turn's axis equals the turn's single layer moves
 * to its rotated destination, and pawn `facing` rotates along with it. Every turn is
 * exactly one layer deep -- this is a BOARD_SIZE-layers-per-axis board, not a 3x3
 * Rubik's cube, so there is no combined/paired "middle slice" move. The two outer
 * layers (depth 0/BOARD_SIZE-1) keep their named letters (U/D/L/R/F/B); the inner
 * layers (depth 1..BOARD_SIZE-2) are addressed by an axis letter (M = x, E = y, S = z)
 * followed by a mandatory depth digit, e.g. "M3" turns only depth 3 along the x axis.
 * Only 90-degree turns are moves: the bare letter turns clockwise, a trailing ' turns
 * counter-clockwise, and a trailing 2 (180 degrees) is rejected -- see enumerateTurns.
 * Ends with boardRecomputeDerivedState (bulk mutation). Unrecognized notation
 * (including 180s like "D2" and wide notation like "Rw", which is not supported --
 * single-layer turns only) leaves the board unchanged. */
void applyTurn(CubeBoard *board, const char *notation);

/* The parsed form applyMoveToBoard calls directly -- no string parsing in the search
 * hot path. Same mutation and derived-state recompute as applyTurn. */
void applyTurnToBoard(CubeBoard *board, Axis axis, int layer, int quarterTurns);

/* Fills outMoves with every legal turn notation (6 outer faces x {1, '} = 12, plus
 * 3 inner axes x (BOARD_SIZE-2) depths x {1, '} -- 48 total at BOARD_SIZE=8), each with
 * kind == MOVE_KIND_LAYER_TURN (packed -- see move.h). 180-degree turns are not a
 * move in this game (they allowed one-move mates from the starting position) and are
 * never enumerated. Unconditional -- does not depend on board state. Returns the
 * number written (<= maxMoves). */
int enumerateTurns(Move *outMoves, int maxMoves);

#endif
