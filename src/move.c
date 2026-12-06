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

static bool sameSquare(Square a, Square b) {
    return a.face == b.face && a.row == b.row && a.col == b.col;
}

static void facingStep(Facing facing, int *rowDelta, int *colDelta) {
    *rowDelta = 0;
    *colDelta = 0;
    switch (facing) {
        case FACING_POS_ROW: *rowDelta = 1; break;
        case FACING_NEG_ROW: *rowDelta = -1; break;
        case FACING_POS_COL: *colDelta = 1; break;
        case FACING_NEG_COL: *colDelta = -1; break;
    }
}

/* The pawn an en-passant capture onto `target` removes: the enemy pawn that just
 * double-stepped through `target`. It stands one step past the target in its own
 * facing direction. When the position records that facing (board->enPassantFacing,
 * the marker after the en-passant square), the victim is exactly that square.
 *
 * Position strings written without the marker fall back to a search: an enemy pawn
 * next to the target whose facing points away from it, with an empty origin one step
 * before the target. On a cube the victim's facing need not match the capturer's
 * axis, so all four neighbours are candidates; the capturer's own axis is tried
 * first, which is the only geometry flat chess has. */
static bool findEnPassantVictim(const CubeBoard *board, Square target, BoardSquare mover, Square *outVictim) {
    if (board->hasEnPassantFacing) {
        int dr, dc;
        facingStep(board->enPassantFacing, &dr, &dc);
        int row = target.row + dr, col = target.col + dc;
        if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) return false;
        Square victim = {target.face, row, col};
        BoardSquare candidate = boardGetSquare(board, victim);
        if (!candidate.occupied || candidate.type != PIECE_PAWN || candidate.color == mover.color) return false;
        *outVictim = victim;
        return true;
    }

    int moverRow, moverCol;
    facingStep((Facing)(mover.facing & SQUARE_FACING_MASK), &moverRow, &moverCol);
    const int steps[4][2] = {
        { -moverRow, -moverCol }, { moverRow, moverCol },
        { moverCol, moverRow }, { -moverCol, -moverRow },
    };
    for (int i = 0; i < 4; i++) {
        int dr = steps[i][0], dc = steps[i][1];
        int victimRow = target.row + dr, victimCol = target.col + dc;
        int originRow = target.row - dr, originCol = target.col - dc;
        if (victimRow < 0 || victimRow >= BOARD_SIZE || victimCol < 0 || victimCol >= BOARD_SIZE) continue;
        if (originRow < 0 || originRow >= BOARD_SIZE || originCol < 0 || originCol >= BOARD_SIZE) continue;
        Square victim = {target.face, victimRow, victimCol};
        BoardSquare candidate = boardGetSquare(board, victim);
        if (!candidate.occupied || candidate.type != PIECE_PAWN || candidate.color == mover.color) continue;
        int facingRow, facingCol;
        facingStep((Facing)(candidate.facing & SQUARE_FACING_MASK), &facingRow, &facingCol);
        if (facingRow != dr || facingCol != dc) continue;
        if (boardGetSquare(board, (Square){target.face, originRow, originCol}).occupied) continue;
        *outVictim = victim;
        return true;
    }
    return false;
}

/* Clears the right(s) a square's king/rook side implies. `aligned` says the square and
 * that color's king share a face and row, so left/right of the king is meaningful;
 * otherwise (or directly under the king) both rights are dropped conservatively. */
static void clearCastlingSide(CastlingRights *rights, PieceColor color, Square square, Square kingSquare, bool aligned) {
    bool kingside = aligned && square.col > kingSquare.col;
    bool queenside = aligned && square.col < kingSquare.col;
    bool both = !kingside && !queenside;
    if (color == COLOR_WHITE) {
        if (kingside || both) rights->whiteKingside = false;
        if (queenside || both) rights->whiteQueenside = false;
    } else {
        if (kingside || both) rights->blackKingside = false;
        if (queenside || both) rights->blackQueenside = false;
    }
}

/* Castling rights are revoked ONLY by real king/rook piece moves -- a layer turn never
 * touches them, which is the whole point of the per-piece SQUARE_MOVED_BIT. A king move
 * clears both of its color's rights; a rook move (or a rook being captured) clears the
 * right for the side it sat on relative to its king. Generation additionally refuses to
 * castle with any king/rook carrying the moved flag, so a stale right can never pair
 * with a piece that has actually moved. */
static void updateCastlingRightsAfterPieceMove(CubeBoard *board, Square from, Square to, PieceType movedType, PieceColor movedColor, BoardSquare captured) {
    CastlingRights rights = board->castling;
    if (movedType == PIECE_KING) {
        if (movedColor == COLOR_WHITE) { rights.whiteKingside = false; rights.whiteQueenside = false; }
        else { rights.blackKingside = false; rights.blackQueenside = false; }
    } else if (movedType == PIECE_ROOK) {
        Square king = board->kingSquare[movedColor];
        bool aligned = board->hasKing[movedColor] && king.face == from.face && king.row == from.row;
        clearCastlingSide(&rights, movedColor, from, king, aligned);
    }
    if (captured.occupied && captured.type == PIECE_ROOK) {
        Square king = board->kingSquare[captured.color];
        bool aligned = board->hasKing[captured.color] && king.face == to.face && king.row == to.row;
        clearCastlingSide(&rights, captured.color, to, king, aligned);
    }
    if (captured.occupied && captured.type == PIECE_KING) {
        if (captured.color == COLOR_WHITE) { rights.whiteKingside = false; rights.whiteQueenside = false; }
        else { rights.blackKingside = false; rights.blackQueenside = false; }
    }
    boardSetCastlingRights(board, rights);
}

void applyMoveToBoard(CubeBoard *board, const Move *move) {
    if (move->kind == MOVE_KIND_PIECE) {
        Square from = moveFromSquare(move);
        Square to = moveToSquare(move);
        BoardSquare piece = boardGetSquare(board, from);
        PieceType movedType = piece.type; // before any promotion rewrite
        BoardSquare captured = boardGetSquare(board, to); // en-passant victims sit elsewhere
        bool isPawn = piece.occupied && piece.type == PIECE_PAWN;

        // En passant: a pawn moving diagonally (both row and column change) onto the
        // EMPTY en-passant target. A pawn that faces along columns changes its column
        // on a plain push, so a column change alone is not a capture. The captured
        // pawn is the one that just double-stepped through the target, not a pawn on
        // the destination square (see findEnPassantVictim).
        bool isEnPassantCapture = isPawn && from.row != to.row && from.col != to.col
            && !boardGetSquare(board, to).occupied
            && board->hasEnPassantTarget && sameSquare(board->enPassantTarget, to);
        if (isEnPassantCapture) {
            Square victim;
            if (findEnPassantVictim(board, to, piece, &victim)) boardClearSquare(board, victim);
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
        // A king or rook that makes a real piece move is marked for life (see the
        // comment above); the flag rides along through any later turn.
        if (piece.type == PIECE_KING || piece.type == PIECE_ROOK) squareSetMoved(&piece, true);
        boardSetSquare(board, to, piece);

        if (isCastling) {
            // The partner rook is wherever generation found it -- not necessarily its
            // home square, since a turn may have carried it (see generateCastlingMoves).
            // It is the nearest same-color rook on the king's row in the direction of
            // travel; generation guaranteed the path to it was empty, so it is the
            // first rook the scan meets past the king's origin.
            int dir = to.col > from.col ? 1 : -1;
            int rookToCol = from.col + dir;
            for (int col = from.col + dir; col >= 0 && col < BOARD_SIZE; col += dir) {
                Square candidate = {from.face, from.row, col};
                BoardSquare rook = boardGetSquare(board, candidate);
                if (rook.occupied && rook.type == PIECE_ROOK && rook.color == piece.color) {
                    boardClearSquare(board, candidate);
                    squareSetMoved(&rook, true);
                    boardSetSquare(board, (Square){from.face, from.row, rookToCol}, rook);
                    break;
                }
            }
        }

        updateCastlingRightsAfterPieceMove(board, from, to, movedType, piece.color, captured);

        // Double-step: a pawn push (not a capture -- exactly one axis changes) of
        // distance 2 sets the en-passant target to the skipped-over square; any other
        // action clears it (boardSetEnPassantTarget handles both directions).
        bool isDoubleStep = isPawn
            && ((from.row == to.row && (to.col - from.col == 2 || from.col - to.col == 2))
                || (from.col == to.col && (to.row - from.row == 2 || from.row - to.row == 2)));
        Square midSquare = {from.face, (from.row + to.row) / 2, (from.col + to.col) / 2};
        boardSetEnPassantTarget(board, isDoubleStep, midSquare);
        if (isDoubleStep) {
            boardSetEnPassantFacing(board, true, (Facing)(piece.facing & SQUARE_FACING_MASK));
        }

        boardSetOwedState(board, false, board->turnOwed);
    } else {
        applyTurnToBoard(board, moveTurnAxis(move), moveTurnLayer(move), moveTurnQuarterTurns(move));
        boardSetEnPassantTarget(board, false, board->enPassantTarget); // turns always clear a pending target
        boardSetOwedState(board, board->moveOwed, false);
    }

    if (!board->moveOwed && !board->turnOwed) {
        boardSetSideToMove(board, board->sideToMove == COLOR_WHITE ? COLOR_BLACK : COLOR_WHITE);
        boardSetOwedState(board, true, true);
    }
}
