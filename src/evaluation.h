#ifndef EVALUATION_H
#define EVALUATION_H

#include "board.h"

/* Material count (standard centipawn values), a small per-face center-over-edge
 * piece-square bonus (sliding pieces are more mobile mid-face than pinned to an edge --
 * the topology differs from a flat board, so this borrows the *idea* of piece-square
 * tables, not literal chess piece-square values), pseudo-legal mobility (a cheap
 * proxy -- see evaluation.c for why this deliberately isn't full check-legal move
 * counting), and king safety (how many of a king's own/adjacent squares the opponent
 * attacks). The latter two are weighted low relative to material -- tiebreakers
 * between otherwise-similar positions, not dominant terms; this matters a lot for
 * cube turns specifically, since a turn never changes material and previously left
 * evaluatePosition's landscape nearly flat across every turn choice. Signed from
 * board->sideToMove's own perspective (positive = good for whoever's turn it is),
 * which is what search.c's negamax requires -- NOT signed from white's perspective
 * like a typical raw evaluation function. */
int evaluatePosition(const CubeBoard *board);

/* Material + piece-square counters only -- historically quiescence's stand-pat. No
 * longer on the search path: quiescence now uses the full evaluatePosition (dropping
 * the king-safety/mobility terms silently cost the engine the ability to tell a safe
 * horizon from a lost one), but this cheaper variant is kept and unit-tested as a
 * material-only reference (see evaluation.c). */
int evaluatePositionLight(const CubeBoard *board);

/* The two per-piece eval primitives board.c folds into CubeBoard's incrementally
 * maintained materialScore/pstScore counters (see board.h). Exposed so the counters
 * and evaluatePosition share one source of truth for the values. */
int evalPieceValue(PieceType type);
int evalCenterBonus(int row, int col);

#endif
