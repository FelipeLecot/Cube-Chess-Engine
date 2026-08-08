#include "attacks.h"

#include "piece_moves.h"

static bool inBounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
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
 * square whether or not anything is actually there. */
static bool attackedByPawn(const CubeBoard *board, Square target, PieceColor byColor) {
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
                return true;
            }
        }
    }
    return false;
}

/* Knight/king offsets are symmetric under negation (every {dr,dc} has a matching
 * {-dr,-dc} in the table), so "does an offset from `target` land on a byColor piece of
 * `type`" covers the same squares as generating from the attacker's side would. */
static bool attackedByOffset(const CubeBoard *board, Square target, PieceColor byColor, PieceType type, const int offsets[][2], int offsetCount) {
    for (int i = 0; i < offsetCount; i++) {
        int row = target.row + offsets[i][0];
        int col = target.col + offsets[i][1];
        if (!inBounds(row, col)) continue;
        BoardSquare piece = boardGetSquare(board, (Square){target.face, row, col});
        if (piece.occupied && piece.color == byColor && piece.type == type) return true;
    }
    return false;
}

/* Casts outward from `target` (rather than from every candidate attacker, as
 * generateRayMoves does) confined to target.face -- an attacker on a different face
 * can never threaten target, matching the permanent face-confinement rule. Stops at
 * the first occupied square in each direction; that square attacks target iff it's a
 * byColor piece of `primaryType` or a queen (queens attack along both ray families). */
static bool attackedByRay(const CubeBoard *board, Square target, PieceColor byColor, PieceType primaryType, const int directions[][2], int directionCount) {
    for (int d = 0; d < directionCount; d++) {
        int row = target.row + directions[d][0];
        int col = target.col + directions[d][1];
        while (inBounds(row, col)) {
            BoardSquare piece = boardGetSquare(board, (Square){target.face, row, col});
            if (piece.occupied) {
                if (piece.color == byColor && (piece.type == primaryType || piece.type == PIECE_QUEEN)) return true;
                break;
            }
            row += directions[d][0];
            col += directions[d][1];
        }
    }
    return false;
}

bool squareIsAttacked(const CubeBoard *board, Square target, PieceColor byColor) {
    if (attackedByPawn(board, target, byColor)) return true;
    if (attackedByOffset(board, target, byColor, PIECE_KNIGHT, KNIGHT_OFFSETS, 8)) return true;
    if (attackedByOffset(board, target, byColor, PIECE_KING, KING_OFFSETS, 8)) return true;
    if (attackedByRay(board, target, byColor, PIECE_BISHOP, BISHOP_DIRS, 4)) return true;
    if (attackedByRay(board, target, byColor, PIECE_ROOK, ROOK_DIRS, 4)) return true;
    return false;
}

bool kingInCheck(const CubeBoard *board, PieceColor color) {
    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                Square square = {face, row, col};
                BoardSquare piece = boardGetSquare(board, square);
                if (piece.occupied && piece.type == PIECE_KING && piece.color == color) {
                    PieceColor opponent = (color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
                    return squareIsAttacked(board, square, opponent);
                }
            }
        }
    }
    return false;
}
