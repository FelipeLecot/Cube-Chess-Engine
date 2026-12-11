#include "piece_moves.h"

#include <stdbool.h>

static bool inBounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}
static int addMove(Move *outMoves, int count, int maxMoves, Square from, Square to) {
    if (count >= maxMoves) return count;
    moveMakePiece(&outMoves[count], from, to, MOVE_NO_PROMOTION);
    return count + 1;
}

/* Same square shape as addMove, but a promoting pawn push/capture: emits all four
 * promotion variants (queen first -- the overwhelmingly most common choice, so it
 * should be the variant search tries first). The promoted type rides in the packed
 * Move's promotion field; moveToNotation renders the q/r/b/n suffix at the wire
 * boundary. */
static const PieceType PROMOTION_CHOICES[4] = { PIECE_QUEEN, PIECE_ROOK, PIECE_BISHOP, PIECE_KNIGHT };

static int addPromotionMoves(Move *outMoves, int count, int maxMoves, Square from, Square to) {
    for (int i = 0; i < 4 && count < maxMoves; i++) {
        moveMakePiece(&outMoves[count], from, to, PROMOTION_CHOICES[i]);
        count++;
    }
    return count;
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
 * a +row/+col facing (pushing "up" from a low starting rank) or row/col BOARD_SIZE-2
 * for a -row/-col facing (pushing "down" from a high one) -- generalizes the
 * standard-chess "row 1 (rank 2) / row 6 (rank 7)" home rank to whichever axis this
 * pawn's facing actually pushes along.
 *
 * Boards smaller than 6 have no double step (as in Gardner/Silverman minichess): on
 * a 4x4 face a double step from row 1 would land on the promotion row. */
static bool isPawnHomeSquare(Facing facing, Square from) {
#if BOARD_SIZE < 6
    (void)facing; (void)from;
    return false;
#else
    switch (facing) {
        case FACING_POS_ROW: return from.row == 1;
        case FACING_NEG_ROW: return from.row == BOARD_SIZE - 2;
        case FACING_POS_COL: return from.col == 1;
        case FACING_NEG_COL: return from.col == BOARD_SIZE - 2;
    }
    return false;
#endif
}

/* Mirrors move.c's pawnReachedFarEdge: does this destination sit on the pawn's face's
 * far edge relative to its own facing (i.e. would landing here promote)? */
static bool pawnReachesFarEdge(Facing facing, Square to) {
    switch (facing) {
        case FACING_POS_ROW: return to.row == BOARD_SIZE - 1;
        case FACING_NEG_ROW: return to.row == 0;
        case FACING_POS_COL: return to.col == BOARD_SIZE - 1;
        case FACING_NEG_COL: return to.col == 0;
    }
    return false;
}

/* Pawn diagonal captures (and promotion-captures) -- shared by full and
 * captures-only generation. */
static int generatePawnDiagonals(const CubeBoard *board, Square from, BoardSquare piece, Move *outMoves, int count, int maxMoves) {
    int rowDelta = 0, colDelta = 0;
    facingDelta(piece.facing, &rowDelta, &colDelta);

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
            count = pawnReachesFarEdge(piece.facing, diagSquare)
                ? addPromotionMoves(outMoves, count, maxMoves, from, diagSquare)
                : addMove(outMoves, count, maxMoves, from, diagSquare);
        }
    }
    return count;
}

static int generatePawnMoves(const CubeBoard *board, Square from, BoardSquare piece, Move *outMoves, int count, int maxMoves) {
    int rowDelta = 0, colDelta = 0;
    facingDelta(piece.facing, &rowDelta, &colDelta);

    int pushRow = from.row + rowDelta, pushCol = from.col + colDelta;
    bool singlePushEmpty = false;
    if (inBounds(pushRow, pushCol)) {
        Square pushSquare = {from.face, pushRow, pushCol};
        if (!boardGetSquare(board, pushSquare).occupied) {
            // A far-edge single push promotes -- still generated even in
            // captures-only mode? No: quiet promotions are handled by the caller's
            // forcing-move policy, not here; this function is full mode only.
            count = pawnReachesFarEdge(piece.facing, pushSquare)
                ? addPromotionMoves(outMoves, count, maxMoves, from, pushSquare)
                : addMove(outMoves, count, maxMoves, from, pushSquare);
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

    return generatePawnDiagonals(board, from, piece, outMoves, count, maxMoves);
}

/* Pawn forcing moves for captures-only generation: enemy-capture diagonals (incl.
 * en passant and promotion-captures) plus the quiet single push when it promotes --
 * a promotion radically changes material, so quiescence wants it. */
static int generatePawnForcing(const CubeBoard *board, Square from, BoardSquare piece, Move *outMoves, int count, int maxMoves) {
    int rowDelta = 0, colDelta = 0;
    facingDelta(piece.facing, &rowDelta, &colDelta);

    int pushRow = from.row + rowDelta, pushCol = from.col + colDelta;
    if (inBounds(pushRow, pushCol)) {
        Square pushSquare = {from.face, pushRow, pushCol};
        if (!boardGetSquare(board, pushSquare).occupied && pawnReachesFarEdge(piece.facing, pushSquare)) {
            count = addPromotionMoves(outMoves, count, maxMoves, from, pushSquare);
        }
    }
    return generatePawnDiagonals(board, from, piece, outMoves, count, maxMoves);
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

static int generateOffsetCaptures(const CubeBoard *board, Square from, BoardSquare piece, const int offsets[][2], int offsetCount, Move *outMoves, int count, int maxMoves) {
    for (int i = 0; i < offsetCount; i++) {
        int row = from.row + offsets[i][0];
        int col = from.col + offsets[i][1];
        if (!inBounds(row, col)) continue;
        Square to = {from.face, row, col};
        BoardSquare target = boardGetSquare(board, to);
        if (target.occupied && target.color != piece.color) {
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

static int generateRayCaptures(const CubeBoard *board, Square from, BoardSquare piece, const int directions[][2], int directionCount, Move *outMoves, int count, int maxMoves) {
    for (int d = 0; d < directionCount; d++) {
        int row = from.row + directions[d][0];
        int col = from.col + directions[d][1];
        while (inBounds(row, col)) {
            Square to = {from.face, row, col};
            BoardSquare target = boardGetSquare(board, to);
            if (target.occupied) {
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
 * rook's path still requires empty. Castling only exists at BOARD_SIZE 8. */
#if BOARD_SIZE == 8
static bool squaresEmptyBetween(const CubeBoard *board, Face face, int row, int colA, int colB) {
    int lo = colA < colB ? colA : colB;
    int hi = colA < colB ? colB : colA;
    for (int col = lo + 1; col < hi; col++) {
        if (boardGetSquare(board, (Square){face, row, col}).occupied) return false;
    }
    return true;
}
#endif

/* Castling is a property of the pieces, not of fixed squares: a king that has never
 * made a real piece move (board.h's SQUARE_MOVED_BIT) may castle with any same-color
 * rook that also has never moved, provided the two sit on the same face and row with an
 * empty path between them. The king hops two squares toward that rook and the rook
 * lands on the far side of the king (see move.c's applyMoveToBoard). Because the moved
 * flag travels with the piece through layer turns, a turn carrying the king/rook never
 * revokes castling -- only an actual king/rook piece move does. Under capture-the-king
 * rules (see movegen.h), check never blocks a move -- including this one -- so castling
 * is withheld only for moved pieces / emptiness, not for being in, passing through, or
 * landing in check. */
static int generateCastlingMoves(const CubeBoard *board, Square kingSquare, BoardSquare king, Move *outMoves, int count, int maxMoves) {
#if BOARD_SIZE != 8
    (void)board; (void)kingSquare; (void)king; (void)outMoves; (void)count; (void)maxMoves;
    return count;
#else
    // The king must never have made a real move, and its color must still hold at
    // least one castling right. The right is a coarse per-color gate; the concrete
    // partner is whichever same-color rook on the king's row has also never moved.
    if (squareMoved(king)) return count;
    bool anyRight = (king.color == COLOR_WHITE)
        ? (board->castling.whiteKingside || board->castling.whiteQueenside)
        : (board->castling.blackKingside || board->castling.blackQueenside);
    if (!anyRight) return count;

    Face face = kingSquare.face;
    int row = kingSquare.row;
    for (int col = 0; col < BOARD_SIZE; col++) {
        if (col == kingSquare.col) continue;
        Square rookSquare = {face, row, col};
        BoardSquare rook = boardGetSquare(board, rookSquare);
        if (!rook.occupied || rook.type != PIECE_ROOK || rook.color != king.color || squareMoved(rook)) continue;

        int delta = col - kingSquare.col;
        int dir = delta > 0 ? 1 : -1;
        // The partner must be at least 3 columns away: at 2 its own square would be the
        // king's destination.
        if (delta * dir < 3) continue;

        int destCol = kingSquare.col + 2 * dir;
        if (destCol < 0 || destCol >= BOARD_SIZE) continue;
        if (boardGetSquare(board, (Square){face, row, destCol}).occupied) continue;
        if (!squaresEmptyBetween(board, face, row, kingSquare.col, col)) continue;

        count = addMove(outMoves, count, maxMoves, kingSquare, (Square){face, row, destCol});
    }
    return count;
#endif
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
                        count = generateCastlingMoves(board, from, piece, outMoves, count, maxMoves);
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

/* Forcing moves only -- quiescence's candidate set: captures (incl. en passant),
 * promotion-captures, and quiet promotion pushes. No castling, no quiet moves. Same
 * traversal shape as generatePieceMoves; the per-type capture generators are strictly
 * cheaper than generating everything and filtering afterward. */
int generateCaptureMoves(const CubeBoard *board, PieceColor sideToMove, Move *outMoves, int maxMoves) {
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
                        count = generatePawnForcing(board, from, piece, outMoves, count, maxMoves);
                        break;
                    case PIECE_KNIGHT:
                        count = generateOffsetCaptures(board, from, piece, KNIGHT_OFFSETS, 8, outMoves, count, maxMoves);
                        break;
                    case PIECE_KING:
                        count = generateOffsetCaptures(board, from, piece, KING_OFFSETS, 8, outMoves, count, maxMoves);
                        break;
                    case PIECE_BISHOP:
                        count = generateRayCaptures(board, from, piece, BISHOP_DIRS, 4, outMoves, count, maxMoves);
                        break;
                    case PIECE_ROOK:
                        count = generateRayCaptures(board, from, piece, ROOK_DIRS, 4, outMoves, count, maxMoves);
                        break;
                    case PIECE_QUEEN:
                        count = generateRayCaptures(board, from, piece, QUEEN_DIRS, 8, outMoves, count, maxMoves);
                        break;
                }
            }
        }
    }
    return count;
}

