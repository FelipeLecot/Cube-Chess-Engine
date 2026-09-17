#ifndef MOVE_H
#define MOVE_H

#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "face_axes.h"

/* Moves are PACKED DATA, not strings: the search hot path used to strcmp notations,
 * snprintf them during generation, and re-decode them on every application -- millions
 * of string operations per second. Notation is rendered only at boundaries that need
 * text (JSON responses via engine_ops.c's moveToJson, tests); see moveToNotation.
 *
 * Piece moves: fromIdx/toIdx are SQUARE_INDEX values (see board.h); promotion carries
 * the promoted PieceType for a promoting pawn move, MOVE_NO_PROMOTION otherwise.
 * Layer turns: toIdx packs axis*BOARD_SIZE+layer, promotion byte packs quarterTurns
 * (1/2/3 -- see moveMakeTurn/the accessors below).
 *
 * fromIdx/toIdx are uint16_t, NOT uint8_t: SQUARE_INDEX spans 0..BOARD_FACE_COUNT*
 * BOARD_SQUARES-1 (0..383 at BOARD_SIZE=8), so a byte silently truncated every square
 * on faces L (256..319) and R (320..383) onto U/D -- every piece move touching those
 * two faces decoded to the wrong square, which made /apply-move reject legal L/R moves
 * as "illegal-or-unknown-move". kind/promotion stay single bytes and are ordered after
 * the 16-bit fields so sizeof(Move) is 6, actually smaller than the old padded 8. */
typedef enum {
    MOVE_KIND_PIECE,
    MOVE_KIND_LAYER_TURN
} MoveKind;

typedef struct {
    uint16_t fromIdx;
    uint16_t toIdx;
    uint8_t kind; // MoveKind
    uint8_t promotion;
} Move;

#define MOVE_NO_PROMOTION 0xFF

static inline Square moveFromSquare(const Move *m) {
    Square s;
    s.face = (Face)(m->fromIdx / BOARD_SQUARES);
    s.row = (m->fromIdx / BOARD_SIZE) % BOARD_SIZE;
    s.col = m->fromIdx % BOARD_SIZE;
    return s;
}

static inline Square moveToSquare(const Move *m) {
    Square s;
    s.face = (Face)(m->toIdx / BOARD_SQUARES);
    s.row = (m->toIdx / BOARD_SIZE) % BOARD_SIZE;
    s.col = m->toIdx % BOARD_SIZE;
    return s;
}

static inline void moveMakePiece(Move *m, Square from, Square to, int promotion /* PieceType or MOVE_NO_PROMOTION */) {
    m->kind = MOVE_KIND_PIECE;
    m->fromIdx = (uint16_t)SQUARE_INDEX(from);
    m->toIdx = (uint16_t)SQUARE_INDEX(to);
    m->promotion = (uint8_t)promotion;
}

static inline void moveMakeTurn(Move *m, Axis axis, int layer, int quarterTurns) {
    m->kind = MOVE_KIND_LAYER_TURN;
    m->fromIdx = MOVE_NO_PROMOTION; // unused for turns
    m->toIdx = (uint16_t)((int)axis * BOARD_SIZE + layer);
    m->promotion = (uint8_t)quarterTurns;
}

static inline Axis moveTurnAxis(const Move *m) { return (Axis)(m->toIdx / BOARD_SIZE); }
static inline int moveTurnLayer(const Move *m) { return m->toIdx % BOARD_SIZE; }
static inline int moveTurnQuarterTurns(const Move *m) { return m->promotion; }

/* Same-kind + same-everything equality -- trivial field compare now that moves carry
 * no strings. */
static inline bool moveEquals(const Move *a, const Move *b) {
    return a->kind == b->kind && a->fromIdx == b->fromIdx
        && a->toIdx == b->toIdx && a->promotion == b->promotion;
}

/* Renders the wire notation into out[16]: "Fa2a3" (+ optional lowercase q/r/b/n
 * suffix for promotions) for piece moves, "U"/"M3'"/"D2"-style for layer turns. */
void moveToNotation(const Move *move, char out[16]);

/* Wire-notation utilities. These remain the canonical encoding rules (the web client
 * and tests depend on the exact grammar) but live at the boundary now -- nothing in
 * the search hot path decodes strings. */
void moveEncodePieceMove(Square from, Square to, char outNotation[16]);
bool moveDecodePieceMoveFull(const char *notation, Square *outFrom, Square *outTo, PieceType *outPromotion);
bool moveDecodePieceMove(const char *notation, Square *outFrom, Square *outTo);

/* Single-square notation: {faceChar}{colChar}{rowChar}, e.g. "Fe3" -- used by the
 * position grammar's en-passant token (see board.c) and nothing else hot. */
void moveEncodeSquare(Square square, char outToken[4]);
bool moveDecodeSquare(const char *token, Square *outSquare);

/* Applies `move` to `board` in place: relocates/captures for MOVE_KIND_PIECE, or the
 * packed layer-turn rotation for MOVE_KIND_LAYER_TURN. Either way marks the
 * corresponding half of the turn no-longer-owed (via boardSetOwedState), and once
 * BOTH halves are done flips sideToMove and resets both to owed. Maintains all of
 * CubeBoard's derived state incrementally; does NOT rebuild board.position (callers
 * that need the string call boardRefreshPosition explicitly -- search never does). */
void applyMoveToBoard(CubeBoard *board, const Move *move);

#endif
