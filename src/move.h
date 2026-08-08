#ifndef MOVE_H
#define MOVE_H

#include <stdbool.h>

#include "board.h"

/* TODO(rules-engine): notation covers piece moves and layer turns (see
 * moveEncodePieceMove and cube_turns.h's enumerateTurns), but the Move struct itself
 * carries no from/to structure -- callers that need it decode the notation string. */

typedef enum {
    MOVE_KIND_PIECE,
    MOVE_KIND_LAYER_TURN
} MoveKind;

typedef struct {
    MoveKind kind;
    char notation[16];
} Move;

/* Piece-move notation: {faceChar}{fromColChar}{fromRowChar}{toColChar}{toRowChar},
 * e.g. "Fe2e4" -- a piece move never changes face (only a layer turn does), so one
 * face letter suffices. Col letters 'a'-'h' = col 0-7; row digits '1'-'8' = row 0-7. */
void moveEncodePieceMove(Square from, Square to, char outNotation[16]);
bool moveDecodePieceMove(const char *notation, Square *outFrom, Square *outTo);

/* Single-square notation: {faceChar}{colChar}{rowChar}, e.g. "Fe3" -- the same square
 * encoding moveEncodePieceMove uses for each half of a piece move, reused wherever a
 * lone square needs to round-trip through a string (the en-passant target token in the
 * position grammar; see board.h). */
void moveEncodeSquare(Square square, char outToken[4]);
bool moveDecodeSquare(const char *token, Square *outSquare);

/* Applies `move` to `board` in place: relocates/captures for MOVE_KIND_PIECE (decoded
 * via moveDecodePieceMove), or calls cube_turns.h's applyTurn for MOVE_KIND_LAYER_TURN.
 * Either way, marks the corresponding half of the turn as no-longer-owed
 * (moveOwed/turnOwed -- see board.h), and once BOTH halves are done, flips sideToMove
 * and resets both back to true for the next player's turn. Always leaves
 * board->position canonically up to date (calls boardRefreshPosition). Deep-copy the
 * board before calling this if you need to keep the pre-move state (e.g. movegen.c's
 * check-legality filter, search.c's tree search) -- there is no unmake. */
void applyMoveToBoard(CubeBoard *board, const Move *move);

#endif
