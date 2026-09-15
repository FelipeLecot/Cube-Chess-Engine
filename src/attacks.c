#include "attacks.h"

#include <string.h>

#include "piece_moves.h"

static bool inBounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

/* Precomputed ray walks: for each in-face origin (row*BOARD_SIZE+col), per direction,
 * the exact bounded sequence of (dr,dc) steps out to the face edge -- replaces per-query
 * bounds checks and stepping arithmetic on the hottest attack path. Directions are
 * indexed as the first four diagonal (bishop-like), last four orthogonal (rook-like),
 * matching piece_moves.c's BISHOP_DIRS/ROOK_DIRS order. Face-independent: rays never
 * leave their own face, so only row/col matter. Built once by initAttackTables(),
 * which initZobrist() invokes (it is the engine's de-facto single init hook). */
typedef struct { int8_t dr, dc; } Delta;
static Delta RAY_WALKS[BOARD_SQUARES][8][BOARD_SIZE - 1];
static int RAY_LEN[BOARD_SQUARES][8];

void initAttackTables(void) {
    static const int ALL_DIRS[8][2] = {
        {1, 1}, {1, -1}, {-1, 1}, {-1, -1}, // bishop-like first...
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}    // ...rook-like last
    };
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            for (int d = 0; d < 8; d++) {
                int len = 0;
                int r = row + ALL_DIRS[d][0], c = col + ALL_DIRS[d][1];
                while (inBounds(r, c)) {
                    RAY_WALKS[row * BOARD_SIZE + col][d][len].dr = (int8_t)(r - row);
                    RAY_WALKS[row * BOARD_SIZE + col][d][len].dc = (int8_t)(c - col);
                    len++;
                    r += ALL_DIRS[d][0];
                    c += ALL_DIRS[d][1];
                }
                RAY_LEN[row * BOARD_SIZE + col][d] = len;
            }
        }
    }
}

/* Lazy guard so the tables exist even if a caller skipped initZobrist (some test
 * suites exercise attacks directly). Cheap after the first call. */
static void ensureAttackTables(void) {
    static bool ready = false;
    if (!ready) {
        initAttackTables();
        ready = true;
    }
}

static void facingDelta(Facing facing, int *rowDelta, int *colDelta) {
    switch (facing) {
        case FACING_POS_ROW: *rowDelta = 1; *colDelta = 0; break;
        case FACING_NEG_ROW: *rowDelta = -1; *colDelta = 0; break;
        case FACING_POS_COL: *rowDelta = 0; *colDelta = 1; break;
        case FACING_NEG_COL: *rowDelta = 0; *colDelta = -1; break;
    }
}

/* Reverse of generatePawnMoves' diagonal-capture pattern: instead of "where can a pawn
 * at `from` capture," this asks "which squares, if they held a same-facing pawn, could
 * capture on `target`." Occupancy-independent (unlike pawn move generation, which
 * requires the diagonal target to be enemy-occupied to be a move) -- a pawn attacks a
 * square whether or not anything is actually there.
 *
 * All three attackedBy* helpers return the attacking PIECE TYPE on success or -1 on
 * miss, so callers can weigh an attack by what's delivering it (see evaluation.c's
 * king safety) without a second scan. */
static int attackedByPawn(const CubeBoard *board, Square target, PieceColor byColor) {
    for (int f = 0; f < 4; f++) {
        Facing facing = (Facing)f;
        int rowDelta, colDelta;
        facingDelta(facing, &rowDelta, &colDelta);

        int attackerRows[2], attackerCols[2];
        if (rowDelta != 0) {
            attackerRows[0] = target.row - rowDelta; attackerCols[0] = target.col - 1;
            attackerRows[1] = target.row - rowDelta; attackerCols[1] = target.col + 1;
        } else {
            attackerRows[0] = target.row - 1; attackerCols[0] = target.col - colDelta;
            attackerRows[1] = target.row + 1; attackerCols[1] = target.col - colDelta;
        }

        for (int i = 0; i < 2; i++) {
            if (!inBounds(attackerRows[i], attackerCols[i])) continue;
            Square candidate = {target.face, attackerRows[i], attackerCols[i]};
            BoardSquare piece = boardGetSquare(board, candidate);
            if (piece.occupied && piece.type == PIECE_PAWN && piece.color == byColor && piece.facing == facing) {
                return PIECE_PAWN;
            }
        }
    }
    return -1;
}

/* Knight/king offsets are symmetric under negation (every {dr,dc} has a matching
 * {-dr,-dc} in the table), so "does an offset from `target` land on a byColor piece of
 * `type`" covers the same squares as generating from the attacker's side would. */
static int attackedByOffset(const CubeBoard *board, Square target, PieceColor byColor, PieceType type, const int offsets[][2], int offsetCount) {
    for (int i = 0; i < offsetCount; i++) {
        int row = target.row + offsets[i][0];
        int col = target.col + offsets[i][1];
        if (!inBounds(row, col)) continue;
        BoardSquare piece = boardGetSquare(board, (Square){target.face, row, col});
        if (piece.occupied && piece.color == byColor && piece.type == type) return type;
    }
    return -1;
}

/* Casts outward from `target` (rather than from every candidate attacker, as
 * generateRayMoves does) confined to target.face -- an attacker on a different face
 * can never threaten target, matching the permanent face-confinement rule. Stops at
 * the first occupied square in each direction; that square attacks target iff it's a
 * byColor piece of `primaryType` or a queen (queens attack along both ray families).
 * dirBase/dirCount select the precomputed ray walks: 0/4 diagonals, 4/4 orthogonals. */
static int attackedByRay(const CubeBoard *board, Square target, PieceColor byColor, PieceType primaryType, int dirBase, int dirCount) {
    ensureAttackTables();
    const Delta (*walks)[BOARD_SIZE - 1] = &RAY_WALKS[target.row * BOARD_SIZE + target.col][dirBase];
    const int *lens = &RAY_LEN[target.row * BOARD_SIZE + target.col][dirBase];
    for (int d = 0; d < dirCount; d++) {
        for (int k = 0; k < lens[d]; k++) {
            BoardSquare piece = board->squares[target.face][target.row + walks[d][k].dr][target.col + walks[d][k].dc];
            if (piece.occupied) {
                if (piece.color == byColor && (piece.type == primaryType || piece.type == PIECE_QUEEN)) {
                    return piece.type == PIECE_QUEEN ? PIECE_QUEEN : primaryType;
                }
                break;
            }
        }
    }
    return -1;
}

int squareAttackerType(const CubeBoard *board, Square target, PieceColor byColor) {
    // Ordered least-to-most valuable so callers asking "what's the weakest piece
    // attacking here" get it directly from the first hit.
    int t = attackedByPawn(board, target, byColor);
    if (t >= 0) return t;
    t = attackedByOffset(board, target, byColor, PIECE_KNIGHT, KNIGHT_OFFSETS, 8);
    if (t >= 0) return t;
    t = attackedByOffset(board, target, byColor, PIECE_KING, KING_OFFSETS, 8);
    if (t >= 0) return t;
    t = attackedByRay(board, target, byColor, PIECE_BISHOP, 0, 4);
    if (t >= 0) return t;
    t = attackedByRay(board, target, byColor, PIECE_ROOK, 4, 4);
    if (t >= 0) return t;
    return -1;
}

bool squareIsAttacked(const CubeBoard *board, Square target, PieceColor byColor) {
    return squareAttackerType(board, target, byColor) >= 0;
}

bool kingInCheck(const CubeBoard *board, PieceColor color) {
    // The king's square is maintained incrementally (see board.h) -- no more
    // full-board scan per check query on the search hot path.
    if (!board->hasKing[color]) return false;
    PieceColor opponent = (color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    return squareIsAttacked(board, board->kingSquare[color], opponent);
}
