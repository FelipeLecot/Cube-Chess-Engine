#ifndef ZOBRIST_H
#define ZOBRIST_H

#include <stdint.h>

#include "board.h"

/* Zobrist hashing over this engine's actual state space -- harder than a flat-board
 * engine's because a cube position isn't just "piece on square":
 *   - BOARD_FACE_COUNT faces x BOARD_SIZE*BOARD_SIZE squares x 6 piece types x 2
 *     colors, the base piece/square/color key.
 *   - a second table XORed in only for pawns, keyed by Facing: two positions with
 *     identical piece placement but different pawn facing are different positions
 *     here (facing determines push/capture direction), which a flat-board engine
 *     never has to represent at all.
 *   - a moved flag (see board.h's SQUARE_MOVED_BIT) on kings/rooks, since a moved
 *     king/rook changes which castling moves are legal.
 *   - castling rights, en-passant target square, and side to move, same as any FEN
 *     positional hash.
 *   - moveOwed/turnOwed (see board.h): which half of a turn is still owed changes
 *     which moves are legal from an otherwise-identical board, so two boards with the
 *     same pieces but different owed-state must hash differently too, or the
 *     transposition table (see tt.h) would wrongly conflate them.
 * initZobrist() must run once before any hash use anywhere (see main.c and
 * wasm/bindings.c's wasm_init -- both native and WASM entry points already call it, a
 * holdover from when this was a stub proving the module boundary existed; now it's
 * load-bearing).
 *
 * The hash is maintained INCREMENTALLY on CubeBoard (board->hash -- see board.h):
 * boardSetSquare/boardClearSquare (and applyTurn's bulk add/remove helpers) XOR
 * piece/facing/moved keys in and out as squares change, and the non-square state
 * (castling/ep/side-to-move/owed) is updated through the small board.c setter helpers
 * that XOR the corresponding diff. zobristHash() therefore just
 * returns the cached key; the full-rebuild path survives as
 * zobristRecomputeBoardHash() for boardFromPosition, applyTurn's bulk mutation, and
 * tests that cross-check incremental vs from-scratch. */
void initZobrist(void);
uint64_t zobristHash(const CubeBoard *board);

/* Full rebuild of board->hash from the current position -- one pass over the whole
 * board, used where many
 * squares change at once or to verify the incremental path (see test_zobrist.c). */
void zobristRecomputeBoardHash(CubeBoard *board);

/* Key primitives for board.c's incremental updates. */
uint64_t zobristSquareKey(Face face, int row, int col, PieceType type, PieceColor color);
uint64_t zobristPawnFacingKey(Face face, int row, int col, Facing facing);
/* XORed in for any square whose piece carries the moved flag (see board.h's
 * SQUARE_MOVED_BIT). Castling legality depends on it, so positions identical except
 * for a king/rook's moved bit must hash apart. */
uint64_t zobristMovedKey(Face face, int row, int col);
uint64_t zobristCastlingKey(int castlingIndex);
uint64_t zobristEnPassantKey(Face face, int row, int col);
/* XORed in next to the en-passant key when the double-stepping pawn's facing is
 * known: it decides which pawn an en-passant capture removes. */
uint64_t zobristEnPassantFacingKey(Facing facing);
uint64_t zobristSideToMoveKey(void);
uint64_t zobristMoveOwedKey(void);
uint64_t zobristTurnOwedKey(void);
int zobristCastlingIndex(const CastlingRights *rights);

#endif
