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
 * face's plane. */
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
    bool whiteKingside, whiteQueenside, blackKingside, blackQueenside;
} CastlingRights;

typedef struct {
    BoardSquare squares[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
    PieceColor sideToMove;
    CastlingRights castling;
    bool hasEnPassantTarget;
    Square enPassantTarget;    // meaningful only if hasEnPassantTarget

    /* Turn-taking state: each color owes exactly one piece move and one layer turn
     * (either order) before play passes to the other color -- mirrors gameStore.ts's
     * moveOwed/turnOwed exactly. Request-level state, NOT parsed from `position` (see
     * boardFromPosition) -- same category as the sibling `depth` JSON field in
     * /analyze, not board state. Defaults to true/true (nothing played yet this turn)
     * for any board built via boardFromPosition; callers that need otherwise (e.g.
     * engine_ops.c mid-turn) set these explicitly after parsing. */
    bool moveOwed, turnOwed;

    char position[256]; // canonical encoded form -- see boardFromPosition
} CubeBoard;

char faceToChar(Face face);
Face faceFromChar(char c);

/* Castling home squares -- PROVISIONAL, hardcoded to apps/web/src/mock/mockGame.ts's
 * placeholder starting layout (the only starting position that exists anywhere in this
 * repo today): white's home face is F row 0, black's is B row 7, king on col 4, rooks
 * on col 0 (queenside) / col 7 (kingside). Revisit once a real cube-chess starting
 * layout is designed. */
Square castlingKingHomeSquare(PieceColor color);
Square castlingRookHomeSquare(PieceColor color, bool kingside);

BoardSquare boardGetSquare(const CubeBoard *board, Square square);
void boardSetSquare(CubeBoard *board, Square square, BoardSquare value);
void boardClearSquare(CubeBoard *board, Square square);

/* Re-derives board->position from board->squares/sideToMove/castling/enPassantTarget.
 * Call after mutating those fields directly (see cube_turns.c's applyTurn) so
 * board.position -- what engine_ops.c echoes back in JSON responses -- stays in sync.
 * Does NOT encode moveOwed/turnOwed -- those are request-level state, not part of the
 * position string (see CubeBoard above). */
void boardRefreshPosition(CubeBoard *board);

/* Parses the custom position grammar:
 *   <U-block>:<D-block>:<F-block>:<B-block>:<L-block>:<R-block> <sideToMove> <castling> <enPassant>
 * Each block is 8 ranks joined by '/', ranks listed row=7 down to row=0, each rank
 * listing col=0..7 left to right. A rank is digits 1-8 for empty-square runs, or a
 * piece letter (P N B R Q K white, p n b r q k black). A pawn letter is immediately
 * followed by one facing marker: ^ = FACING_POS_ROW, v = FACING_NEG_ROW,
 * > = FACING_POS_COL, < = FACING_NEG_COL. sideToMove is 'w' or 'b'.
 * <castling> is a FEN-style subset of "KQkq" in that order (K/Q = white kingside/
 * queenside, k/q = black), or "-" if neither side has any rights left.
 * <enPassant> is the skipped-over target square in move.h's 3-char square notation
 * (moveEncodeSquare/moveDecodeSquare, e.g. "Fe3"), or "-" if none. Both trailing
 * tokens are optional; if omitted entirely, they default to "-" "-" (no rights, no
 * target) rather than "KQkq -" -- conservative, and it means every position string
 * written before these tokens existed still parses unchanged.
 * Malformed input falls back permissively (unrecognized face/piece letters default to
 * FACE_U / PIECE_PAWN) rather than failing -- matches this codebase's existing
 * stub-era tolerance of malformed JSON fields. The returned board's `position` field
 * is always the canonical re-encoding, not necessarily an echo of the input.
 * moveOwed/turnOwed are set to true/true (see CubeBoard above); callers needing
 * otherwise set them explicitly after this call. */
CubeBoard boardFromPosition(const char *position);

#endif
