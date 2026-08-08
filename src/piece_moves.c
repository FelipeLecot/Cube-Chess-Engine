#include "piece_moves.h"

#include <stdbool.h>

#include "attacks.h"

static bool inBounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

static int addMove(Move *outMoves, int count, int maxMoves, Square from, Square to) {
    if (count >= maxMoves) return count;
    outMoves[count].kind = MOVE_KIND_PIECE;
    moveEncodePieceMove(from, to, outMoves[count].notation);
    return count + 1;
}

static void facingDelta(Facing facing, int *rowDelta, int *colDelta) {
    switch (facing) {
        case FACING_POS_ROW: *rowDelta = 1; *colDelta = 0; break;
        case FACING_NEG_ROW: *rowDelta = -1; *colDelta = 0; break;
        case FACING_POS_COL: *rowDelta = 0; *colDelta = 1; break;
        case FACING_NEG_COL: *rowDelta = 0; *colDelta = -1; break;
    }
}

/* A pawn's home square (eligible for a double-step opening push) is row 1 or col 1 for
 * a +row/+col facing (pushing "up" from a low starting rank) or row 6 / col 6 for a
 * -row/-col facing (pushing "down" from a high one) -- generalizes the standard-chess
 * "row 1 (rank 2) / row 6 (rank 7)" home rank to whichever axis this pawn's facing
 * actually pushes along. */
static bool isPawnHomeSquare(Facing facing, Square from) {
    switch (facing) {
        case FACING_POS_ROW: return from.row == 1;
        case FACING_NEG_ROW: return from.row == 6;
        case FACING_POS_COL: return from.col == 1;
        case FACING_NEG_COL: return from.col == 6;
    }
    return false;
}

static int generatePawnMoves(const CubeBoard *board, Square from, BoardSquare piece, Move *outMoves, int count, int maxMoves) {
    int rowDelta = 0, colDelta = 0;
    facingDelta(piece.facing, &rowDelta, &colDelta);

    int pushRow = from.row + rowDelta, pushCol = from.col + colDelta;
    bool singlePushEmpty = false;
    if (inBounds(pushRow, pushCol)) {
        Square pushSquare = {from.face, pushRow, pushCol};
        if (!boardGetSquare(board, pushSquare).occupied) {
            count = addMove(outMoves, count, maxMoves, from, pushSquare);
            singlePushEmpty = true;
        }
    }

    if (singlePushEmpty && isPawnHomeSquare(piece.facing, from)) {
        int doubleRow = from.row + 2 * rowDelta, doubleCol = from.col + 2 * colDelta;
        if (inBounds(doubleRow, doubleCol)) {
            Square doubleSquare = {from.face, doubleRow, doubleCol};
            if (!boardGetSquare(board, doubleSquare).occupied) {
                count = addMove(outMoves, count, maxMoves, from, doubleSquare);
            }
        }
    }

    int diagRows[2], diagCols[2];
    if (rowDelta != 0) {
        diagRows[0] = from.row + rowDelta; diagCols[0] = from.col + 1;
        diagRows[1] = from.row + rowDelta; diagCols[1] = from.col - 1;
    } else {
        diagRows[0] = from.row + 1; diagCols[0] = from.col + colDelta;
        diagRows[1] = from.row - 1; diagCols[1] = from.col + colDelta;
    }

    for (int i = 0; i < 2; i++) {
        if (!inBounds(diagRows[i], diagCols[i])) continue;
        Square diagSquare = {from.face, diagRows[i], diagCols[i]};
        BoardSquare target = boardGetSquare(board, diagSquare);
        bool isEnPassantTarget = board->hasEnPassantTarget
            && board->enPassantTarget.face == from.face
            && board->enPassantTarget.row == diagRows[i]
            && board->enPassantTarget.col == diagCols[i];
        if ((target.occupied && target.color != piece.color) || isEnPassantTarget) {
            count = addMove(outMoves, count, maxMoves, from, diagSquare);
        }
    }
    return count;
}

static int generateOffsetMoves(const CubeBoard *board, Square from, BoardSquare piece, const int offsets[][2], int offsetCount, Move *outMoves, int count, int maxMoves) {
    for (int i = 0; i < offsetCount; i++) {
        int row = from.row + offsets[i][0];
        int col = from.col + offsets[i][1];
        if (!inBounds(row, col)) continue;
        Square to = {from.face, row, col};
        BoardSquare target = boardGetSquare(board, to);
        if (!target.occupied || target.color != piece.color) {
            count = addMove(outMoves, count, maxMoves, from, to);
        }
    }
    return count;
}

static int generateRayMoves(const CubeBoard *board, Square from, BoardSquare piece, const int directions[][2], int directionCount, Move *outMoves, int count, int maxMoves) {
    for (int d = 0; d < directionCount; d++) {
        int row = from.row + directions[d][0];
        int col = from.col + directions[d][1];
        while (inBounds(row, col)) {
            Square to = {from.face, row, col};
            BoardSquare target = boardGetSquare(board, to);
            if (!target.occupied) {
                count = addMove(outMoves, count, maxMoves, from, to);
            } else {
                if (target.color != piece.color) count = addMove(outMoves, count, maxMoves, from, to);
                break;
            }
            row += directions[d][0];
            col += directions[d][1];
        }
    }
    return count;
}

/* True if every square strictly between colA and colB (exclusive of both) on `row` of
 * `face` is empty -- used to check the squares a castling king/rook must pass over,
 * including the queenside "b-file" square the king never actually steps on but the
 * rook's path still requires empty. */
static bool squaresEmptyBetween(const CubeBoard *board, Face face, int row, int colA, int colB) {
    int lo = colA < colB ? colA : colB;
    int hi = colA < colB ? colB : colA;
    for (int col = lo + 1; col < hi; col++) {
        if (boardGetSquare(board, (Square){face, row, col}).occupied) return false;
    }
    return true;
}

/* Castling home squares are provisional (see board.h's castlingKingHomeSquare doc
 * comment); this generation assumes `kingSquare` already sits on its home square,
 * which board->castling's rights guarantee (see move.h's applyMoveToBoard --
 * updateCastlingRights revokes a right the instant the king or rook isn't literally on
 * its home square, from any cause: capture, ordinary move, or a layer turn scattering
 * it elsewhere). Filters for "king doesn't start, pass through, or land on an attacked
 * square" right here, since that's intrinsic to castling's own legality -- not the
 * general leaves-your-own-king-in-check filter movegen.c applies afterward (which,
 * per Phase 2, only applies to the turn-completing half-action anyway; castling's rule
 * is stricter and unconditional). */
static int generateCastlingMoves(const CubeBoard *board, Square kingSquare, PieceColor color, Move *outMoves, int count, int maxMoves) {
    PieceColor opponent = (color == COLOR_WHITE) ? COLOR_BLACK : COLOR_WHITE;
    bool kingside = (color == COLOR_WHITE) ? board->castling.whiteKingside : board->castling.blackKingside;
    bool queenside = (color == COLOR_WHITE) ? board->castling.whiteQueenside : board->castling.blackQueenside;

    if (squareIsAttacked(board, kingSquare, opponent)) return count; // can't castle out of check

    if (kingside) {
        Square rookHome = castlingRookHomeSquare(color, true);
        Square transit = {kingSquare.face, kingSquare.row, kingSquare.col + 1};
        Square dest = {kingSquare.face, kingSquare.row, kingSquare.col + 2};
        if (squaresEmptyBetween(board, kingSquare.face, kingSquare.row, kingSquare.col, rookHome.col)
            && !squareIsAttacked(board, transit, opponent) && !squareIsAttacked(board, dest, opponent)) {
            count = addMove(outMoves, count, maxMoves, kingSquare, dest);
        }
    }
    if (queenside) {
        Square rookHome = castlingRookHomeSquare(color, false);
        Square transit = {kingSquare.face, kingSquare.row, kingSquare.col - 1};
        Square dest = {kingSquare.face, kingSquare.row, kingSquare.col - 2};
        if (squaresEmptyBetween(board, kingSquare.face, kingSquare.row, kingSquare.col, rookHome.col)
            && !squareIsAttacked(board, transit, opponent) && !squareIsAttacked(board, dest, opponent)) {
            count = addMove(outMoves, count, maxMoves, kingSquare, dest);
        }
    }
    return count;
}

const int KNIGHT_OFFSETS[8][2] = { {1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2} };
const int KING_OFFSETS[8][2] = { {1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1} };
const int BISHOP_DIRS[4][2] = { {1,1},{1,-1},{-1,1},{-1,-1} };
const int ROOK_DIRS[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
const int QUEEN_DIRS[8][2] = { {1,1},{1,-1},{-1,1},{-1,-1},{1,0},{-1,0},{0,1},{0,-1} };

int generatePieceMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves) {
    int count = 0;
    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT && count < maxMoves; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE && count < maxMoves; row++) {
            for (int col = 0; col < BOARD_SIZE && count < maxMoves; col++) {
                Square from = {face, row, col};
                BoardSquare piece = boardGetSquare(board, from);
                if (!piece.occupied || piece.color != sideToMove) continue;

                switch (piece.type) {
                    case PIECE_PAWN:
                        count = generatePawnMoves(board, from, piece, outMoves, count, maxMoves);
                        break;
                    case PIECE_KNIGHT:
                        count = generateOffsetMoves(board, from, piece, KNIGHT_OFFSETS, 8, outMoves, count, maxMoves);
                        break;
                    case PIECE_KING:
                        count = generateOffsetMoves(board, from, piece, KING_OFFSETS, 8, outMoves, count, maxMoves);
                        count = generateCastlingMoves(board, from, piece.color, outMoves, count, maxMoves);
                        break;
                    case PIECE_BISHOP:
                        count = generateRayMoves(board, from, piece, BISHOP_DIRS, 4, outMoves, count, maxMoves);
                        break;
                    case PIECE_ROOK:
                        count = generateRayMoves(board, from, piece, ROOK_DIRS, 4, outMoves, count, maxMoves);
                        break;
                    case PIECE_QUEEN:
                        count = generateRayMoves(board, from, piece, QUEEN_DIRS, 8, outMoves, count, maxMoves);
                        break;
                }
            }
        }
    }
    return count;
}
