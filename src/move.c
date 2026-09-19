#include "move.h"

#include <stdio.h>
#include <string.h>

#include "attacks.h"
#include "cube_turns.h"

/* ---- Wire notation (boundary-only; nothing in search touches strings) ---- */

void moveEncodePieceMove(Square from, Square to, char outNotation[16]) {
    snprintf(outNotation, 16, "%c%c%c%c%c",
        faceToChar(from.face),
        (char)('a' + from.col), (char)('1' + from.row),
        (char)('a' + to.col), (char)('1' + to.row));
}

static char promotionSuffix(PieceType type) {
    switch (type) {
        case PIECE_QUEEN: return 'q';
        case PIECE_ROOK: return 'r';
        case PIECE_BISHOP: return 'b';
        case PIECE_KNIGHT: return 'n';
        default: return '?';
    }
}

void moveToNotation(const Move *move, char out[16]) {
    if (move->kind == MOVE_KIND_PIECE) {
        moveEncodePieceMove(moveFromSquare(move), moveToSquare(move), out);
        if (move->promotion != MOVE_NO_PROMOTION) {
            size_t len = strlen(out);
            if (len + 1 < 16) {
                out[len] = promotionSuffix((PieceType)move->promotion);
                out[len + 1] = '\0';
            }
        }
        return;
    }
    // Layer turn: outer layers are a bare letter; inner layers letter + depth digit.
    Axis axis = moveTurnAxis(move);
    int layer = moveTurnLayer(move);
    // Indexed by AXIS_X/AXIS_Y/AXIS_Z (see face_axes.h): U/D sit on the y axis, R/L on
    // x, F/B on z. Getting this order wrong silently swaps U<->R and D<->L in every
    // generated move -- the client then applies a different physical turn than the
    // server accepted, desyncing the game (see test_cube_turns.c's axis assertions).
    static const char OUTER_LETTERS[3][2] = { {'R', 'L'}, {'U', 'D'}, {'F', 'B'} };
    // Axis order must match cube_turns.c's INNER_AXES: M = x, E = y, S = z.
    static const char INNER_LETTERS[3] = { 'M', 'E', 'S' };
    size_t pos = 0;
    bool isOuter = (layer == 0 || layer == BOARD_SIZE - 1);
    if (isOuter) {
        // Outer layer: which named face sits at this depth depends on the axis.
        const char pair[2] = { OUTER_LETTERS[axis][0], OUTER_LETTERS[axis][1] };
        out[pos++] = layer == 0 ? pair[1] : pair[0];
    } else {
        out[pos++] = INNER_LETTERS[(int)axis];
        out[pos++] = (char)('0' + layer);
    }
    // Undo the real-cube-notation direction correction (see cube_turns.c's
    // outerFaceDir/innerAxisDir) to render the letter a human/client would type.
    // move->promotion is reused to carry a turn move's raw quarterTurns (1/2/3).
    int dir = isOuter ? outerFaceDir(layer) : innerAxisDir(axis);
    int notationQuarterTurns = ((move->promotion * dir) % 4 + 4) % 4;
    if (notationQuarterTurns == 2) out[pos++] = '2';
    else if (notationQuarterTurns == 3) out[pos++] = '\'';
    out[pos] = '\0';
}

bool moveDecodePieceMoveFull(const char *notation, Square *outFrom, Square *outTo, PieceType *outPromotion) {
    if (notation == NULL) return false;
    size_t len = strlen(notation);
    // 5 chars = base move (decodes as queen promotion if it happens to be one); 6 = explicit q/r/b/n suffix.
    if (len != 5 && len != 6) return false;

    int fromCol = notation[1] - 'a';
    int fromRow = notation[2] - '1';
    int toCol = notation[3] - 'a';
    int toRow = notation[4] - '1';
    if (fromCol < 0 || fromCol > BOARD_SIZE - 1 || fromRow < 0 || fromRow > BOARD_SIZE - 1) return false;
    if (toCol < 0 || toCol > BOARD_SIZE - 1 || toRow < 0 || toRow > BOARD_SIZE - 1) return false;

    Face face = faceFromChar(notation[0]);
    outFrom->face = face;
    outFrom->row = fromRow;
    outFrom->col = fromCol;
    outTo->face = face;
    outTo->row = toRow;
    outTo->col = toCol;

    if (outPromotion) {
        *outPromotion = PIECE_QUEEN;
        if (len == 6) {
            switch (notation[5]) {
                case 'q': *outPromotion = PIECE_QUEEN; break;
                case 'r': *outPromotion = PIECE_ROOK; break;
                case 'b': *outPromotion = PIECE_BISHOP; break;
                case 'n': *outPromotion = PIECE_KNIGHT; break;
                default: return false;
            }
        }
    }
    return true;
}

bool moveDecodePieceMove(const char *notation, Square *outFrom, Square *outTo) {
    return moveDecodePieceMoveFull(notation, outFrom, outTo, NULL);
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
    if (col < 0 || col > BOARD_SIZE - 1 || row < 0 || row > BOARD_SIZE - 1) return false;

    outSquare->face = faceFromChar(token[0]);
    outSquare->row = row;
    outSquare->col = col;
    return true;
}

/* ---- Board application (packed data end-to-end; no decoding) ---- */

static bool squareHasPiece(const CubeBoard *board, Square square, PieceType type, PieceColor color) {
    BoardSquare occupant = boardGetSquare(board, square);
    return occupant.occupied && occupant.type == type && occupant.color == color;
}

/* A pawn's far edge relative to its own facing promotes. */
static bool pawnReachedFarEdge(Facing facing, Square to) {
    switch (facing) {
        case FACING_POS_ROW: return to.row == BOARD_SIZE - 1;
        case FACING_NEG_ROW: return to.row == 0;
        case FACING_POS_COL: return to.col == BOARD_SIZE - 1;
        case FACING_NEG_COL: return to.col == 0;
    }
    return false;
}

/* Recomputed fresh after every move (piece or turn): a right survives iff it already
 * held AND the relevant king/rook is still literally on its home square right now.
 * This one rule covers ordinary king/rook moves, either being captured, and a layer
 * turn scattering either piece to another face, without special-casing turns --
 * "still on the home square" doesn't care how the piece got moved or stayed put. */
static void updateCastlingRights(CubeBoard *board) {
    CastlingRights rights = board->castling;
    bool whiteKingHome = squareHasPiece(board, castlingKingHomeSquare(COLOR_WHITE), PIECE_KING, COLOR_WHITE);
    bool blackKingHome = squareHasPiece(board, castlingKingHomeSquare(COLOR_BLACK), PIECE_KING, COLOR_BLACK);

    rights.whiteKingside = rights.whiteKingside && whiteKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_WHITE, true), PIECE_ROOK, COLOR_WHITE);
    rights.whiteQueenside = rights.whiteQueenside && whiteKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_WHITE, false), PIECE_ROOK, COLOR_WHITE);
    rights.blackKingside = rights.blackKingside && blackKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_BLACK, true), PIECE_ROOK, COLOR_BLACK);
    rights.blackQueenside = rights.blackQueenside && blackKingHome
        && squareHasPiece(board, castlingRookHomeSquare(COLOR_BLACK, false), PIECE_ROOK, COLOR_BLACK);
    boardSetCastlingRights(board, rights);
}

void applyMoveToBoard(CubeBoard *board, const Move *move) {
    if (move->kind == MOVE_KIND_PIECE) {
        Square from = moveFromSquare(move);
        Square to = moveToSquare(move);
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

        // Promotion piece: anything outside Q/R/B/N falls back to queen (defensive;
        // movegen always sets one of the four).
        PieceType promo = PIECE_QUEEN;
        if (move->promotion == PIECE_QUEEN || move->promotion == PIECE_ROOK
            || move->promotion == PIECE_BISHOP || move->promotion == PIECE_KNIGHT) {
            promo = (PieceType)move->promotion;
        }

        boardClearSquare(board, from);
        if (isPawn && pawnReachedFarEdge(piece.facing, to)) piece.type = promo;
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
        // distance 2 sets the en-passant target to the skipped-over square; any other
        // action clears it (boardSetEnPassantTarget handles both directions).
        bool isDoubleStep = isPawn
            && ((from.row == to.row && (to.col - from.col == 2 || from.col - to.col == 2))
                || (from.col == to.col && (to.row - from.row == 2 || to.row - from.row == 2)));
        Square midSquare = {from.face, (from.row + to.row) / 2, (from.col + to.col) / 2};
        boardSetEnPassantTarget(board, isDoubleStep, midSquare);

        boardSetOwedState(board, false, board->turnOwed);
    } else {
        applyTurnToBoard(board, moveTurnAxis(move), moveTurnLayer(move), moveTurnQuarterTurns(move));
        boardSetEnPassantTarget(board, false, board->enPassantTarget); // turns always clear a pending target
        boardSetOwedState(board, board->moveOwed, false);
    }

    updateCastlingRights(board);

    if (!board->moveOwed && !board->turnOwed) {
        boardSetSideToMove(board, board->sideToMove == COLOR_WHITE ? COLOR_BLACK : COLOR_WHITE);
        boardSetOwedState(board, true, true);
    }
}
