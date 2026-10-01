#ifndef PIECE_MOVES_H
#define PIECE_MOVES_H

#include "board.h"
#include "move.h"

/* Pseudo-legal movement for every sideToMove-colored piece, confined to each piece's
 * current face -- rays/jumps/steps terminate at the face's 0..BOARD_SIZE-1 edge, never continue
 * onto a physically adjacent face. Includes pawn double-step (from its facing-relative
 * home square), en passant capture (via board->enPassantTarget), and castling (via the
 * per-piece moved flag: an unmoved king with an unmoved same-color rook on its face
 * and row, empty path only -- capture-the-king rules mean check never blocks a move, so
 * castling is not filtered for passing through or landing on an attacked square, unlike
 * standard chess). A promoting pawn move is emitted as all
 * four promotion variants (see move.h); the promoted type rides in the packed Move.
 * "Pseudo-legal" and "legal" mean the same thing everywhere in this engine now -- see
 * movegen.h's generateLegalMoves. Returns the number of moves written (<= maxMoves). */
int generatePieceMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves);

/* Forcing moves only (quiescence's candidate set): captures including en passant,
 * promotion-captures, and quiet promotion pushes. No castling, no quiet moves. */
int generateCaptureMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves);

/* Offset/direction tables shared with attacks.c, which needs the exact same jump/ray
 * shapes to compute attacked squares (a square is attacked iff an enemy piece could
 * move to it under these same patterns, modulo pawns -- see attacks.c). */
extern const int KNIGHT_OFFSETS[8][2];
extern const int KING_OFFSETS[8][2];
extern const int BISHOP_DIRS[4][2];
extern const int ROOK_DIRS[4][2];
extern const int QUEEN_DIRS[8][2];

#endif
