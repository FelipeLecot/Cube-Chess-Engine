#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>

#define BOARD_FACE_COUNT 6
#define BOARD_SIZE 8

typedef enum { FACE_U = 0, FACE_D = 1, FACE_F = 2, FACE_B = 3, FACE_L = 4, FACE_R = 5 } Face;
typedef enum { PIECE_PAWN, PIECE_KNIGHT, PIECE_BISHOP, PIECE_ROOK, PIECE_QUEEN, PIECE_KING } PieceType;
typedef enum { COLOR_WHITE, COLOR_BLACK } PieceColor;

/* In-face-plane direction, meaningful only for PIECE_PAWN. Rotates through applyTurn
 * (see cube_turns.c) via the same vector-rotation math used for squares, so a pawn
 * carried by a turn ends up facing a direction that's still actually in its new
 * face's plane. TODO(rules-engine): pawns still don't support double-step opening
 * moves, en passant, or promotion -- see docs/superpowers/specs/
 * 2026-07-28-cube-turn-aware-engine-design.md for the full deferred-rules list. */
typedef enum { FACING_POS_ROW, FACING_NEG_ROW, FACING_POS_COL, FACING_NEG_COL } Facing;

typedef struct {
    Face face;
    int row; // 0..7
    int col; // 0..7
} Square;

typedef struct {
    bool occupied;
    PieceType type;
    PieceColor color;
    Facing facing; // meaningful only when type == PIECE_PAWN
} BoardSquare;

typedef struct {
    BoardSquare squares[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
    PieceColor sideToMove;
    char position[256]; // canonical encoded form -- see boardFromPosition
} CubeBoard;

char faceToChar(Face face);
Face faceFromChar(char c);

BoardSquare boardGetSquare(const CubeBoard *board, Square square);
void boardSetSquare(CubeBoard *board, Square square, BoardSquare value);
void boardClearSquare(CubeBoard *board, Square square);

/* Re-derives board->position from board->squares/sideToMove. Call after mutating
 * squares directly (see cube_turns.c's applyTurn) so board.position -- what
 * engine_ops.c echoes back in JSON responses -- stays in sync. */
void boardRefreshPosition(CubeBoard *board);

/* Parses the custom position grammar:
 *   <U-block>:<D-block>:<F-block>:<B-block>:<L-block>:<R-block> <sideToMove>
 * Each block is 8 ranks joined by '/', ranks listed row=7 down to row=0, each rank
 * listing col=0..7 left to right. A rank is digits 1-8 for empty-square runs, or a
 * piece letter (P N B R Q K white, p n b r q k black). A pawn letter is immediately
 * followed by one facing marker: ^ = FACING_POS_ROW, v = FACING_NEG_ROW,
 * > = FACING_POS_COL, < = FACING_NEG_COL. sideToMove is 'w' or 'b'. Malformed input
 * falls back permissively (unrecognized face/piece letters default to FACE_U /
 * PIECE_PAWN) rather than failing -- matches this codebase's existing stub-era
 * tolerance of malformed JSON fields. The returned board's `position` field is
 * always the canonical re-encoding, not necessarily an echo of the input. */
CubeBoard boardFromPosition(const char *position);

#endif
