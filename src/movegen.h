#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"
#include "move.h"

/* 512, not 256: a many-queen position's sliding-move count alone can exceed 256 on the
 * 384-square board (8 queens x ~27 moves = 216, plus more queens via promotion), and
 * generateLegalMoves silently truncates at maxMoves -- an imported/constructed
 * position must never lose moves. Turn notations are capped at 72/54 regardless.
 * Each Move is 6 bytes (see move.h), so this costs 3KB per stack frame (see justfile's
 * STACK_SIZE). */
#define MAX_LEGAL_MOVES 512

/* Pseudo-legal piece moves for board->sideToMove (only if board->moveOwed), plus every
 * syntactically valid layer-turn notation (only if board->turnOwed) -- see
 * piece_moves.h and cube_turns.h's enumerateTurns. No check-legality filtering; see
 * generateLegalMoves for that. Returns the number of moves written (<= maxMoves). */
int generatePseudoLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

/* Capture-the-king rules: every pseudo-legal move is a legal move. Leaving, or moving
 * into, check is allowed -- it's simply risky, since the opponent can capture the
 * exposed king on their next half-action and win outright (see search.c's hasKing
 * terminal check and engine_ops.c's addGameOverField). There is no self-check
 * filtering at all here; this is currently just generatePseudoLegalMoves under a
 * second name, kept distinct because callers (search, engine_ops, tests) conceptually
 * want "the legal moves", and a future rule that DOES filter here (if one is ever
 * added) shouldn't require renaming every call site. Returns the number of moves
 * written (<= maxMoves). */
int generateLegalMoves(const CubeBoard *board, Move *outMoves, int maxMoves);

#endif
