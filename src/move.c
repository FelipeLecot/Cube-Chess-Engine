#include "move.h"

#include <stdio.h>
#include <string.h>

#include "cube_turns.h"

void moveEncodePieceMove(Square from, Square to, char outNotation[16]) {
    snprintf(outNotation, 16, "%c%c%c%c%c",
        faceToChar(from.face),
        (char)('a' + from.col), (char)('1' + from.row),
        (char)('a' + to.col), (char)('1' + to.row));
}

bool moveDecodePieceMove(const char *notation, Square *outFrom, Square *outTo) {
    if (notation == NULL || strlen(notation) != 5) return false;

    int fromCol = notation[1] - 'a';
    int fromRow = notation[2] - '1';
    int toCol = notation[3] - 'a';
    int toRow = notation[4] - '1';
    if (fromCol < 0 || fromCol > 7 || fromRow < 0 || fromRow > 7) return false;
    if (toCol < 0 || toCol > 7 || toRow < 0 || toRow > 7) return false;

    Face face = faceFromChar(notation[0]);
    outFrom->face = face;
    outFrom->row = fromRow;
    outFrom->col = fromCol;
    outTo->face = face;
    outTo->row = toRow;
    outTo->col = toCol;
    return true;
}

void moveEncodeSquare(Square square, char outToken[4]) {
    snprintf(outToken, 4, "%c%c%c",
        faceToChar(square.face),
        (char)('a' + square.col), (char)('1' + square.row));
}

bool moveDecodeSquare(const char *token, Square *outSquare) {
    if (token == NULL || strlen(token) != 3) return false;

    int col = token[1] - 'a';
    int row = token[2] - '1';
    if (col < 0 || col > 7 || row < 0 || row > 7) return false;

    outSquare->face = faceFromChar(token[0]);
    outSquare->row = row;
    outSquare->col = col;
    return true;
}

static PieceColor oppositeColor(PieceColor color) {
    return color == COLOR_WHITE ? COLOR_BLACK : COLOR_WHITE;
}

/* A pawn move landing on its face's far edge relative to its own facing auto-promotes
 * to queen -- no promotion-choice UI exists anywhere in the app, and the 6-char
 * piece-move notation has no room for a promotion-piece suffix, so this is the only
 * option until one is built. */
static bool pawnReachedFarEdge(Facing facing, Square to) {
    switch (facing) {
        case FACING_POS_ROW: return to.row == BOARD_SIZE - 1;
        case FACING_NEG_ROW: return to.row == 0;
        case FACING_POS_COL: return to.col == BOARD_SIZE - 1;
        case FACING_NEG_COL: return to.col == 0;
    }
    return false;
}

static bool squareHasPiece(const CubeBoard *board, Square square, PieceType type, PieceColor color) {
    BoardSquare occupant = boardGetSquare(board, square);
    return occupant.occupied && occupant.type == type && occupant.color == color;
}

/* Recomputed fresh after every move (piece or turn): a right survives iff it already
 * held AND the relevant king/rook is still literally on its home square right now.
 * This one rule covers ordinary king/rook moves, either being captured, and a layer
 * turn scattering either piece to another face, without special-casing turns --
 * "still on the home square" doesn't care how the piece got moved or stayed put. */
static void updateCastlingRights(CubeBoard *board) {
    bool whiteKingHome = squareHasPiece(board, castlingKingHomeSquare(COLOR_WHITE), PIECE_KING, COLOR_WHITE);
    bool blackKingHome = squareHasPiece(board, castlingKingHomeSquare(COLOR_BLACK), PIECE_KING, COLOR_BLACK);

    board->castling.whiteKingside = board->castling.whiteKingside && whiteKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_WHITE, true), PIECE_ROOK, COLOR_WHITE);
    board->castling.whiteQueenside = board->castling.whiteQueenside && whiteKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_WHITE, false), PIECE_ROOK, COLOR_WHITE);
    board->castling.blackKingside = board->castling.blackKingside && blackKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_BLACK, true), PIECE_ROOK, COLOR_BLACK);
    board->castling.blackQueenside = board->castling.blackQueenside && blackKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_BLACK, false), PIECE_ROOK, COLOR_BLACK);
}

void applyMoveToBoard(CubeBoard *board, const Move *move) {
    bool clearsEnPassant = true; // most actions clear a pending en-passant target

    if (move->kind == MOVE_KIND_PIECE) {
        Square from, to;
        if (moveDecodePieceMove(move->notation, &from, &to)) {
            BoardSquare piece = boardGetSquare(board, from);
            bool isPawn = piece.occupied && piece.type == PIECE_PAWN;

            // En passant: a pawn moving diagonally onto an EMPTY square only ever
            // happens via en passant (an ordinary diagonal pseudo-legal move requires
            // the target to be enemy-occupied) -- the captured pawn sits beside the
            // mover's origin, not on the destination square.
            bool isEnPassantCapture = isPawn && from.col != to.col && !boardGetSquare(board, to).occupied;
            if (isEnPassantCapture) {
                boardClearSquare(board, (Square){from.face, from.row, to.col});
            }

            // Castling: the king's characteristic 2-square move (piece_moves.c only
            // ever generates this shape for a king via generateCastlingMoves).
            bool isCastling = piece.occupied && piece.type == PIECE_KING
                && from.face == to.face && from.row == to.row
                && (to.col == from.col + 2 || to.col == from.col - 2);

            boardClearSquare(board, from);
            if (isPawn && pawnReachedFarEdge(piece.facing, to)) piece.type = PIECE_QUEEN;
            boardSetSquare(board, to, piece);

            if (isCastling) {
                bool kingside = to.col > from.col;
                Square rookFrom = castlingRookHomeSquare(piece.color, kingside);
                Square rookTo = {from.face, from.row, kingside ? from.col + 1 : from.col - 1};
                BoardSquare rook = boardGetSquare(board, rookFrom);
                boardClearSquare(board, rookFrom);
                boardSetSquare(board, rookTo, rook);
            }

            // Double-step: a pawn push (not a capture -- exactly one axis changes) of
            // distance 2 sets the en-passant target to the skipped-over square.
            bool isDoubleStep = isPawn
                && ((from.row == to.row && (to.col - from.col == 2 || from.col - to.col == 2))
                    || (from.col == to.col && (to.row - from.row == 2 || from.row - to.row == 2)));
            if (isDoubleStep) {
                board->hasEnPassantTarget = true;
                board->enPassantTarget = (Square){from.face, (from.row + to.row) / 2, (from.col + to.col) / 2};
                clearsEnPassant = false;
            }

            board->moveOwed = false;
        }
    } else {
        applyTurn(board, move->notation); // mutates squares in place, refreshes position
        board->turnOwed = false;
    }

    if (clearsEnPassant) board->hasEnPassantTarget = false;
    updateCastlingRights(board);

    if (!board->moveOwed && !board->turnOwed) {
        board->sideToMove = oppositeColor(board->sideToMove);
        board->moveOwed = true;
        board->turnOwed = true;
    }

    boardRefreshPosition(board);
}
