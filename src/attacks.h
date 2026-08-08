#ifndef ATTACKS_H
#define ATTACKS_H

#include <stdbool.h>

#include "board.h"

/* Whether `target` is attacked by any `byColor` piece, confined to target.face (an
 * attacker on a different face can never threaten target -- the same permanent
 * face-confinement rule piece_moves.c already enforces for movement). Occupancy-only
 * check: does not consider whose turn it is or move legality, just "could a byColor
 * piece capture on this square right now." */
bool squareIsAttacked(const CubeBoard *board, Square target, PieceColor byColor);

/* Whether `color`'s king is currently attacked by the opposing color. False if `color`
 * has no king on the board (movegen tests routinely build boards without one). */
bool kingInCheck(const CubeBoard *board, PieceColor color);

#endif
