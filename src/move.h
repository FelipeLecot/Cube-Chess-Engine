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

#endif
