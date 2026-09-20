#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

/* Central geometry knobs: 6 cube faces, each BOARD_SIZE x BOARD_SIZE squares.
 * BOARD_SIZE can be overridden at compile time (-DBOARD_SIZE=6 for a 6x6x6 board);
 * every in-face row/col/square-index derivation elsewhere must come from here. */
#ifndef BOARD_SIZE
#define BOARD_SIZE 8
#endif
#define BOARD_FACE_COUNT 6
#define BOARD_SQUARES (BOARD_SIZE * BOARD_SIZE) /* squares per face */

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
    int row; // 0..BOARD_SIZE-1
    int col; // 0..BOARD_SIZE-1
} Square;

/* Deliberately byte-packed: CubeBoard gets struct-copied once per move application
 * across the entire search tree -- at 4-byte enums this struct alone made a board
 * copy ~6.6KB instead of ~1.8KB. Enum values assigned into these fields compare
 * against their enum constants exactly as before. */
typedef struct {
    uint8_t occupied;
    uint8_t type;   // PieceType
    uint8_t color;  // PieceColor
    uint8_t facing; // Facing -- meaningful only when type == PIECE_PAWN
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

    /* Worst-case canonical position string: every square a pawn with facing marker
     * ("P^" = 2 chars) plus rank separators, all faces, plus the trailing
     * " <w|b> <castling> <enPassant>" tokens. Sized from BOARD_SIZE so no legal
     * position can ever be truncated (the old fixed [256] silently cut off
     * pawn-heavy positions -- full-pawn boards encode to ~830 chars at size 8). */
    char position[BOARD_FACE_COUNT * (BOARD_SIZE * 2 * BOARD_SIZE + (BOARD_SIZE - 1))
                  + (BOARD_FACE_COUNT - 1) + 24];

    /* Derived state, maintained INCREMENTALLY (O(1) per square change) by
     * boardSetSquare/boardClearSquare and the board* setter helpers below -- the
     * search hot path used to pay for full-board rescans and a full position-string
     * rebuild after every single move application. Recomputed from scratch (one pass
     * over all BOARD_FACE_COUNT*BOARD_SIZE*BOARD_SIZE squares) by
     * boardFromPosition ends with and what applyTurn's bulk mutation calls; also what
     * tests use to cross-check the incremental path.
     * NOTE: board.position is NOT auto-refreshed on mutation anymore -- it's only
     * rebuilt when something actually needs the string (API responses), never inside
     * search. */
    uint64_t hash;          // Zobrist key -- see zobrist.h
    int materialScore[2];   // sum of evalPieceValue per color (kings contribute 0)
    int pstScore[2];        // sum of evalCenterBonus(row,col) per color
    bool hasKing[2];
    Square kingSquare[2];
} CubeBoard;

/* Compact square index: face*(BOARD_SIZE*BOARD_SIZE) + row*BOARD_SIZE + col, i.e.
 * 0..BOARD_FACE_COUNT*BOARD_SIZE*BOARD_SIZE-1 (0..383 at BOARD_SIZE=8). Packed moves
 * carry these instead of strings; converting back is cheap arithmetic. */
#define SQUARE_INDEX(square) ((square).face * BOARD_SQUARES + (square).row * BOARD_SIZE + (square).col)

void boardSetCastlingRights(CubeBoard *board, CastlingRights rights);
void boardSetEnPassantTarget(CubeBoard *board, bool hasTarget, Square target);
void boardSetSideToMove(CubeBoard *board, PieceColor color);
void boardSetOwedState(CubeBoard *board, bool moveOwed, bool turnOwed);

/* Recomputes hash/material/pst/king state from squares+castling+ep+side+owed in one
 * O(BOARD_FACE_COUNT*BOARD_SIZE*BOARD_SIZE) pass. Call after any bulk mutation that bypasses boardSetSquare (applyTurn)
 * or at the end of parsing. */
void boardRecomputeDerivedState(CubeBoard *board);

char faceToChar(Face face);
Face faceFromChar(char c);

/* Castling home squares -- PROVISIONAL, hardcoded to apps/web/src/mock/mockGame.ts's
 * placeholder starting layout (the only starting position that exists anywhere in this
 * repo today): white's home face is F row 0, black's is B row BOARD_SIZE-1, king on
 * col 4, rooks on col 0 (queenside) / col 7 (kingside). At BOARD_SIZE=8 those are the
 * literal values; other sizes fall back to size-derived squares (king centered, rooks
 * on the edge columns). Revisit once a real cube-chess starting layout is designed. */
Square castlingKingHomeSquare(PieceColor color);
Square castlingRookHomeSquare(PieceColor color, bool kingside);

BoardSquare boardGetSquare(const CubeBoard *board, Square square);
void boardSetSquare(CubeBoard *board, Square square, BoardSquare value);
void boardClearSquare(CubeBoard *board, Square square);

/* Incremental derived-state maintenance, exposed so a bulk permutation can move a
 * piece between squares without a full-board recompute: remove the piece's
 * contribution at `square` (hash, material/pst, king bookkeeping) before it leaves,
 * add it at its destination after. cube_turns.c's applyTurnToBoard uses the pair to
 * turn a layer rotation into ~2*BOARD_SQUARES hash updates instead of a full
 * BOARD_FACE_COUNT*BOARD_SQUARES rescan per applied turn -- the search applies every
 * generated turn at every node, so that rescan dominated total search time. */
void boardRemovePieceContribution(CubeBoard *board, Square square, BoardSquare piece);
void boardAddPieceContribution(CubeBoard *board, Square square, BoardSquare piece);

/* Re-derives board->position from board->squares/sideToMove/castling/enPassantTarget.
 * Call after mutating those fields directly (see cube_turns.c's applyTurn) so
 * board.position -- what engine_ops.c echoes back in JSON responses -- stays in sync.
 * Does NOT encode moveOwed/turnOwed -- those are request-level state, not part of the
 * position string (see CubeBoard above). */
void boardRefreshPosition(CubeBoard *board);

/* Parses the custom position grammar:
 *   <U-block>:<D-block>:<F-block>:<B-block>:<L-block>:<R-block> <sideToMove> <castling> <enPassant>
 * Each block is BOARD_SIZE ranks joined by '/', ranks listed row=BOARD_SIZE-1 down to
 * row=0, each rank listing col=0..BOARD_SIZE-1 left to right. A rank is digits 1 through
 * BOARD_SIZE for empty-square runs, or a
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
