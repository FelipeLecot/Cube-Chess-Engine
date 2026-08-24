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

/* The same question as squareIsAttacked, answered with WHICH piece type delivers the
 * weakest attack: returns the attacking PieceType (PIECE_PAWN..PIECE_QUEEN) or -1 if
 * `target` is not attacked. Ordered least-to-most valuable, so the first hit is the
 * least valuable attacker -- lets evaluation weight an attack by what's delivering it
 * without a second scan (see evaluation.c's kingExposure). */
int squareAttackerType(const CubeBoard *board, Square target, PieceColor byColor);

/* Whether `color`'s king is currently attacked by the opposing color. False if `color`
 * has no king on the board -- true in some test fixtures, and, under capture-the-king
 * rules (see movegen.h), a real reachable game state too, once that king is captured.
 * Uses the board's incrementally maintained king square (see board.h). */
bool kingInCheck(const CubeBoard *board, PieceColor color);

/* Builds the precomputed ray-walk tables used by the attack queries. Idempotent and
 * cheap; called from initZobrist() (the engine's single init hook) so every entry
 * point that already calls initZobrist gets tables without further wiring. */
void initAttackTables(void);

#endif
