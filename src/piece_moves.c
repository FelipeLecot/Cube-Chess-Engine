#include "piece_moves.h"

#include <stdbool.h>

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

static int generatePawnMoves(const CubeBoard *board, Square from, BoardSquare piece, Move *outMoves, int count, int maxMoves) {
    int rowDelta = 0, colDelta = 0;
    facingDelta(piece.facing, &rowDelta, &colDelta);

    int pushRow = from.row + rowDelta, pushCol = from.col + colDelta;
    if (inBounds(pushRow, pushCol)) {
        Square pushSquare = {from.face, pushRow, pushCol};
        if (!boardGetSquare(board, pushSquare).occupied) {
            count = addMove(outMoves, count, maxMoves, from, pushSquare);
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
        if (target.occupied && target.color != piece.color) {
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

static const int KNIGHT_OFFSETS[8][2] = { {1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2} };
static const int KING_OFFSETS[8][2] = { {1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1} };
static const int BISHOP_DIRS[4][2] = { {1,1},{1,-1},{-1,1},{-1,-1} };
static const int ROOK_DIRS[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
static const int QUEEN_DIRS[8][2] = { {1,1},{1,-1},{-1,1},{-1,-1},{1,0},{-1,0},{0,1},{0,-1} };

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
