#ifndef PIECE_MOVES_H
#define PIECE_MOVES_H

#include "board.h"
#include "move.h"

/* Pseudo-legal movement for every sideToMove-colored piece, confined to each piece's
 * current face -- rays/jumps/steps terminate at the face's 0..7 edge, never continue
 * onto a physically adjacent face. No check detection, no castling, no en passant, no
 * promotion, no pawn double-step opening move. Returns the number of moves written
 * (<= maxMoves). */
int generatePieceMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves);

#endif
