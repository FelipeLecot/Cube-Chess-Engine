#ifndef ZOBRIST_H
#define ZOBRIST_H

#include <stdint.h>

#include "board.h"

/* Zobrist hashing over this engine's actual state space -- harder than a flat
 * 64-square engine's because a cube position isn't just "piece on square":
 *   - 6 faces x 64 squares x 6 piece types x 2 colors, the base piece/square/color key.
 *   - a second table XORed in only for pawns, keyed by Facing: two positions with
 *     identical piece placement but different pawn facing are different positions
 *     here (facing determines push/capture direction), which a flat-board engine
 *     never has to represent at all.
 *   - castling rights, en-passant target square, and side to move, same as any FEN
 *     positional hash.
 *   - moveOwed/turnOwed (see board.h): which half of a turn is still owed changes
 *     which moves are legal from an otherwise-identical board, so two boards with the
 *     same pieces but different owed-state must hash differently too, or the
 *     transposition table (see tt.h) would wrongly conflate them.
 * initZobrist() must run once before zobristHash() is called anywhere (see main.c and
 * wasm/bindings.c's wasm_init -- both native and WASM entry points already call it, a
 * holdover from when this was a stub proving the module boundary existed; now it's
 * load-bearing). */
void initZobrist(void);
uint64_t zobristHash(const CubeBoard *board);

#endif
