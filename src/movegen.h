#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"
#include "move.h"

#define MAX_LEGAL_MOVES 256

/* Pseudo-legal piece moves for board->sideToMove (only if board->moveOwed), plus every
 * syntactically valid layer-turn notation (only if board->turnOwed) -- see
 * piece_moves.h and cube_turns.h's enumerateTurns. No check-legality filtering; see
 * generateLegalMoves for that. Returns the number of moves written (<= maxMoves). */
int generatePseudoLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

/* generatePseudoLegalMoves, filtered to check-legal. A turn here is two half-actions
 * (one piece move, one layer turn, either order); self-check is only validated at the
 * full-turn boundary (see move.h's applyMoveToBoard for how moveOwed/turnOwed track
 * that boundary), so only the turn-COMPLETING half is filtered here -- the first half
 * of a fresh turn is returned unfiltered (it may transiently leave the mover's own
 * king in check, to be resolved or not by the second half). Returns the number of
 * moves written (<= maxMoves). */
int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

#endif
