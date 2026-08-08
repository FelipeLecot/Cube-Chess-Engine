#ifndef PIECE_MOVES_H
#define PIECE_MOVES_H

#include "board.h"
#include "move.h"

/* Pseudo-legal movement for every sideToMove-colored piece, confined to each piece's
 * current face -- rays/jumps/steps terminate at the face's 0..7 edge, never continue
 * onto a physically adjacent face. Includes pawn double-step (from its facing-relative
 * home square), en passant capture (via board->enPassantTarget), and castling (via
 * board->castling and attacks.h's squareIsAttacked -- castling itself is filtered for
 * "does the king pass through or land on an attacked square" right here, since that's
 * intrinsic to castling's legality, not the general self-check filter movegen.c applies
 * on top). Promotion happens on application (see move.h's applyMoveToBoard), not here --
 * a pawn move onto the far edge is generated the same as any other push/capture.
 * Check-legality beyond castling's own attacked-square rule is layered on top by
 * movegen.c. Returns the number of moves written (<= maxMoves). */
int generatePieceMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves);

/* Offset/direction tables shared with attacks.c, which needs the exact same jump/ray
 * shapes to compute attacked squares (a square is attacked iff an enemy piece could
 * move to it under these same patterns, modulo pawns -- see attacks.c). */
extern const int KNIGHT_OFFSETS[8][2];
extern const int KING_OFFSETS[8][2];
extern const int BISHOP_DIRS[4][2];
extern const int ROOK_DIRS[4][2];
extern const int QUEEN_DIRS[8][2];

#endif
