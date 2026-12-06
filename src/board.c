#include "board.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

#include "evaluation.h"
#include "move.h"
#include "zobrist.h"

char faceToChar(Face face) {
    switch (face) {
        case FACE_U: return 'U';
        case FACE_D: return 'D';
        case FACE_F: return 'F';
        case FACE_B: return 'B';
        case FACE_L: return 'L';
        case FACE_R: return 'R';
    }
    return 'U';
}

Face faceFromChar(char c) {
    switch (c) {
        case 'U': return FACE_U;
        case 'D': return FACE_D;
        case 'F': return FACE_F;
        case 'B': return FACE_B;
        case 'L': return FACE_L;
        case 'R': return FACE_R;
    }
    return FACE_U;
}

BoardSquare boardGetSquare(const CubeBoard *board, Square square) {
    return board->squares[square.face][square.row][square.col];
}

/* XOR one occupied piece's full contribution (piece key + pawn facing key + eval
 * counters) into or out of the derived state. sign via the two callers below.
 * Non-static: cube_turns.c's applyTurnToBoard applies a layer rotation as a bulk
 * permutation and removes/re-adds each moved piece's contribution directly, instead
 * of paying for a full-board recompute per turn (see the header comment there). */
void boardRemovePieceContribution(CubeBoard *board, Square square, BoardSquare piece) {
    board->hash ^= zobristSquareKey(square.face, square.row, square.col, piece.type, piece.color);
    if (piece.type == PIECE_PAWN) {
        board->hash ^= zobristPawnFacingKey(square.face, square.row, square.col, piece.facing);
    }
    if (squareMoved(piece)) board->hash ^= zobristMovedKey(square.face, square.row, square.col);
    board->materialScore[piece.color] -= evalPieceValue(piece.type);
    board->pstScore[piece.color] -= evalCenterBonus(square.row, square.col);
    if (piece.type == PIECE_KING && board->hasKing[piece.color]
        && SQUARE_INDEX(board->kingSquare[piece.color]) == SQUARE_INDEX(square)) {
        board->hasKing[piece.color] = false;
    }
}

/* Non-static for the same reason as boardRemovePieceContribution above. */
void boardAddPieceContribution(CubeBoard *board, Square square, BoardSquare piece) {
    board->hash ^= zobristSquareKey(square.face, square.row, square.col, piece.type, piece.color);
    if (piece.type == PIECE_PAWN) {
        board->hash ^= zobristPawnFacingKey(square.face, square.row, square.col, piece.facing);
    }
    if (squareMoved(piece)) board->hash ^= zobristMovedKey(square.face, square.row, square.col);
    board->materialScore[piece.color] += evalPieceValue(piece.type);
    board->pstScore[piece.color] += evalCenterBonus(square.row, square.col);
    if (piece.type == PIECE_KING) {
        board->hasKing[piece.color] = true;
        board->kingSquare[piece.color] = square;
    }
}

void boardSetSquare(CubeBoard *board, Square square, BoardSquare value) {
    BoardSquare *slot = &board->squares[square.face][square.row][square.col];
    // Overwrites count: a capture lands on an occupied square without clearing it
    // first (see applyMoveToBoard), so whatever is in the slot must leave the
    // derived-state totals before the new occupant enters.
    if (slot->occupied) boardRemovePieceContribution(board, square, *slot);
    if (value.occupied) boardAddPieceContribution(board, square, value);
    *slot = value;
}

void boardClearSquare(CubeBoard *board, Square square) {
    BoardSquare empty = {0};
    boardSetSquare(board, square, empty);
}

void boardSetCastlingRights(CubeBoard *board, CastlingRights rights) {
    int oldIndex = zobristCastlingIndex(&board->castling);
    int newIndex = zobristCastlingIndex(&rights);
    if (oldIndex != newIndex) {
        board->hash ^= zobristCastlingKey(oldIndex) ^ zobristCastlingKey(newIndex);
    }
    board->castling = rights;
}

void boardSetEnPassantFacing(CubeBoard *board, bool hasFacing, Facing facing) {
    if (board->hasEnPassantFacing) board->hash ^= zobristEnPassantFacingKey(board->enPassantFacing);
    board->hasEnPassantFacing = hasFacing;
    if (hasFacing) {
        board->enPassantFacing = facing;
        board->hash ^= zobristEnPassantFacingKey(facing);
    }
}

void boardSetEnPassantTarget(CubeBoard *board, bool hasTarget, Square target) {
    boardSetEnPassantFacing(board, false, FACING_POS_ROW);
    if (board->hasEnPassantTarget) {
        board->hash ^= zobristEnPassantKey(board->enPassantTarget.face,
                                           board->enPassantTarget.row, board->enPassantTarget.col);
    }
    board->hasEnPassantTarget = hasTarget;
    if (hasTarget) {
        board->enPassantTarget = target;
        board->hash ^= zobristEnPassantKey(target.face, target.row, target.col);
    }
}

void boardSetSideToMove(CubeBoard *board, PieceColor color) {
    if (color != board->sideToMove) {
        board->hash ^= zobristSideToMoveKey();
        board->sideToMove = color;
    }
}

void boardSetOwedState(CubeBoard *board, bool moveOwed, bool turnOwed) {
    if (moveOwed != board->moveOwed) {
        board->hash ^= zobristMoveOwedKey();
        board->moveOwed = moveOwed;
    }
    if (turnOwed != board->turnOwed) {
        board->hash ^= zobristTurnOwedKey();
        board->turnOwed = turnOwed;
    }
}

void boardRecomputeDerivedState(CubeBoard *board) {
    uint64_t hash = 0;

    for (int color = 0; color < 2; color++) {
        board->materialScore[color] = 0;
        board->pstScore[color] = 0;
        board->hasKing[color] = false;
    }

    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                BoardSquare square = board->squares[faceIndex][row][col];
                if (!square.occupied) continue;
                hash ^= zobristSquareKey(face, row, col, square.type, square.color);
                if (square.type == PIECE_PAWN) {
                    hash ^= zobristPawnFacingKey(face, row, col, square.facing);
                }
                if (squareMoved(square)) hash ^= zobristMovedKey(face, row, col);
                board->materialScore[square.color] += evalPieceValue(square.type);
                board->pstScore[square.color] += evalCenterBonus(row, col);
                if (square.type == PIECE_KING) {
                    board->hasKing[square.color] = true;
                    board->kingSquare[square.color] = (Square){face, row, col};
                }
            }
        }
    }

    hash ^= zobristCastlingKey(zobristCastlingIndex(&board->castling));
    if (board->hasEnPassantTarget) {
        hash ^= zobristEnPassantKey(board->enPassantTarget.face, board->enPassantTarget.row,
                                    board->enPassantTarget.col);
    }
    if (board->hasEnPassantFacing) hash ^= zobristEnPassantFacingKey(board->enPassantFacing);
    if (board->sideToMove == COLOR_BLACK) hash ^= zobristSideToMoveKey();
    if (board->moveOwed) hash ^= zobristMoveOwedKey();
    if (board->turnOwed) hash ^= zobristTurnOwedKey();

    board->hash = hash;
}

static const Face FACE_ORDER[BOARD_FACE_COUNT] = { FACE_U, FACE_D, FACE_F, FACE_B, FACE_L, FACE_R };

Square castlingKingHomeSquare(PieceColor color) {
#if BOARD_SIZE == 8
    return color == COLOR_WHITE ? (Square){FACE_F, 0, 3} : (Square){FACE_B, 7, 3};
#else
    // No designed starting layout exists for other sizes -- fall back to size-derived
    // squares (king centered, home row 0 / BOARD_SIZE-1). Only consulted when a
    // castling right exists, which BOARD_SIZE != 8 boards never have (see
    // boardFromPosition's force-clear below).
    return color == COLOR_WHITE ? (Square){FACE_F, 0, BOARD_SIZE / 2}
                                : (Square){FACE_B, BOARD_SIZE - 1, BOARD_SIZE / 2};
#endif
}

Square castlingRookHomeSquare(PieceColor color, bool kingside) {
#if BOARD_SIZE == 8
    if (color == COLOR_WHITE) return kingside ? (Square){FACE_F, 0, 7} : (Square){FACE_F, 0, 0};
    return kingside ? (Square){FACE_B, 7, 7} : (Square){FACE_B, 7, 0};
#else
    if (color == COLOR_WHITE) {
        return kingside ? (Square){FACE_F, 0, BOARD_SIZE - 1} : (Square){FACE_F, 0, 0};
    }
    return kingside ? (Square){FACE_B, BOARD_SIZE - 1, BOARD_SIZE - 1}
                    : (Square){FACE_B, BOARD_SIZE - 1, 0};
#endif
}

static char pieceTypeToChar(PieceType type) {
    switch (type) {
        case PIECE_PAWN: return 'P';
        case PIECE_KNIGHT: return 'N';
        case PIECE_BISHOP: return 'B';
        case PIECE_ROOK: return 'R';
        case PIECE_QUEEN: return 'Q';
        case PIECE_KING: return 'K';
    }
    return 'P';
}

static PieceType pieceTypeFromChar(char upper) {
    switch (upper) {
        case 'P': return PIECE_PAWN;
        case 'N': return PIECE_KNIGHT;
        case 'B': return PIECE_BISHOP;
        case 'R': return PIECE_ROOK;
        case 'Q': return PIECE_QUEEN;
        case 'K': return PIECE_KING;
    }
    return PIECE_PAWN;
}

static char facingToChar(Facing facing) {
    switch (facing) {
        case FACING_POS_ROW: return '^';
        case FACING_NEG_ROW: return 'v';
        case FACING_POS_COL: return '>';
        case FACING_NEG_COL: return '<';
    }
    return '^';
}

static Facing facingFromChar(char c) {
    switch (c) {
        case '^': return FACING_POS_ROW;
        case 'v': return FACING_NEG_ROW;
        case '>': return FACING_POS_COL;
        case '<': return FACING_NEG_COL;
    }
    return FACING_POS_ROW;
}

static void appendChar(char *buf, size_t bufSize, size_t *pos, char c) {
    if (*pos + 1 < bufSize) {
        buf[*pos] = c;
        (*pos)++;
        buf[*pos] = '\0';
    }
}

static void appendStr(char *buf, size_t bufSize, size_t *pos, const char *s) {
    for (; *s != '\0'; s++) appendChar(buf, bufSize, pos, *s);
}

static void castlingToString(CastlingRights rights, char out[5]) {
    size_t pos = 0;
    if (rights.whiteKingside) out[pos++] = 'K';
    if (rights.whiteQueenside) out[pos++] = 'Q';
    if (rights.blackKingside) out[pos++] = 'k';
    if (rights.blackQueenside) out[pos++] = 'q';
    if (pos == 0) out[pos++] = '-';
    out[pos] = '\0';
}

static CastlingRights castlingFromString(const char *token, size_t len) {
    CastlingRights rights = {0};
    for (size_t i = 0; i < len; i++) {
        switch (token[i]) {
            case 'K': rights.whiteKingside = true; break;
            case 'Q': rights.whiteQueenside = true; break;
            case 'k': rights.blackKingside = true; break;
            case 'q': rights.blackQueenside = true; break;
            default: break; // '-' or anything unrecognized grants no rights
        }
    }
    return rights;
}

static void encodePosition(const CubeBoard *board, char *out, size_t outSize) {
    size_t pos = 0;
    if (outSize > 0) out[0] = '\0';

    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = FACE_ORDER[faceIndex];
        for (int row = BOARD_SIZE - 1; row >= 0; row--) {
            int emptyRun = 0;
            for (int col = 0; col < BOARD_SIZE; col++) {
                BoardSquare square = boardGetSquare(board, (Square){face, row, col});
                if (!square.occupied) {
                    emptyRun++;
                    continue;
                }
                if (emptyRun > 0) {
                    appendChar(out, outSize, &pos, (char)('0' + emptyRun));
                    emptyRun = 0;
                }
                char letter = pieceTypeToChar(square.type);
                if (square.color == COLOR_BLACK) letter = (char)tolower((unsigned char)letter);
                appendChar(out, outSize, &pos, letter);
                if (square.type == PIECE_PAWN) {
                    appendChar(out, outSize, &pos, facingToChar(square.facing));
                }
#if BOARD_SIZE == 8
                else if ((square.type == PIECE_KING || square.type == PIECE_ROOK) && squareMoved(square)) {
                    // `*` marks a king/rook that has made a real piece move, so
                    // castling survives layer turns but not piece moves -- see board.h.
                    appendChar(out, outSize, &pos, '*');
                }
#endif
            }
            if (emptyRun > 0) appendChar(out, outSize, &pos, (char)('0' + emptyRun));
            if (row > 0) appendChar(out, outSize, &pos, '/');
        }
        if (faceIndex < BOARD_FACE_COUNT - 1) appendChar(out, outSize, &pos, ':');
    }
    appendChar(out, outSize, &pos, ' ');
    appendChar(out, outSize, &pos, board->sideToMove == COLOR_WHITE ? 'w' : 'b');

    appendChar(out, outSize, &pos, ' ');
    char castlingStr[5];
    castlingToString(board->castling, castlingStr);
    appendStr(out, outSize, &pos, castlingStr);

    appendChar(out, outSize, &pos, ' ');
    if (board->hasEnPassantTarget) {
        char epStr[4];
        moveEncodeSquare(board->enPassantTarget, epStr);
        appendStr(out, outSize, &pos, epStr);
        if (board->hasEnPassantFacing) appendChar(out, outSize, &pos, facingToChar(board->enPassantFacing));
    } else {
        appendChar(out, outSize, &pos, '-');
    }
}

void boardRefreshPosition(CubeBoard *board) {
    encodePosition(board, board->position, sizeof(board->position));
}

CubeBoard boardFromPosition(const char *position) {
    CubeBoard board;
    memset(&board, 0, sizeof(board));
    board.sideToMove = COLOR_WHITE;
    // hasEnPassantTarget = false (no target) already holds from the memset above -- the
    // "-" default for an omitted trailing token.
    board.moveOwed = true;
    board.turnOwed = true;

    if (position == NULL) {
        boardRecomputeDerivedState(&board);
        boardRefreshPosition(&board);
        return board;
    }

    const char *cursor = position;
    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = FACE_ORDER[faceIndex];
        for (int row = BOARD_SIZE - 1; row >= 0; row--) {
            int col = 0;
            while (col < BOARD_SIZE && *cursor != '\0' && *cursor != '/' && *cursor != ':' && *cursor != ' ') {
                char c = *cursor;
                if (c >= '1' && c <= '0' + BOARD_SIZE) {
                    int emptyCount = c - '0';
                    cursor++;
                    for (int i = 0; i < emptyCount && col < BOARD_SIZE; i++) {
                        boardClearSquare(&board, (Square){face, row, col});
                        col++;
                    }
                } else {
                    PieceColor color = (c >= 'A' && c <= 'Z') ? COLOR_WHITE : COLOR_BLACK;
                    PieceType type = pieceTypeFromChar((char)toupper((unsigned char)c));
                    cursor++;
                    Facing facing = FACING_POS_ROW;
                    bool moved = false;
                    if (type == PIECE_PAWN && *cursor != '\0') {
                        facing = facingFromChar(*cursor);
                        cursor++;
                    } else if ((type == PIECE_KING || type == PIECE_ROOK) && *cursor == '*') {
                        moved = true;
                        cursor++;
                    }
                    BoardSquare value = {true, type, color, facing};
                    squareSetMoved(&value, moved);
                    boardSetSquare(&board, (Square){face, row, col}, value);
                    col++;
                }
            }
            if (*cursor == '/') cursor++;
        }
        if (*cursor == ':') cursor++;
    }

    while (*cursor == ' ') cursor++;
    board.sideToMove = (*cursor == 'b') ? COLOR_BLACK : COLOR_WHITE;
    if (*cursor != '\0') cursor++; // past the 'w'/'b' char

    while (*cursor == ' ') cursor++;
    if (*cursor != '\0') {
        const char *tokenStart = cursor;
        size_t tokenLen = 0;
        while (cursor[tokenLen] != '\0' && cursor[tokenLen] != ' ') tokenLen++;
        board.castling = castlingFromString(tokenStart, tokenLen);
        cursor += tokenLen;
    }
#if BOARD_SIZE != 8
    // Castling is disabled by design for non-standard board sizes (the provisional
    // home squares are an 8x8 mock-layout artifact) -- a malformed position carrying
    // rights must not generate castling moves.
    board.castling = (CastlingRights){0};
#endif

    while (*cursor == ' ') cursor++;
    if (*cursor != '\0' && *cursor != '-') {
        // "Fe3" or "Fe3^": the square, then an optional facing marker for the pawn
        // that double-stepped through it.
        char squareToken[4] = {0};
        size_t tokenLen = 0;
        while (cursor[tokenLen] != '\0' && cursor[tokenLen] != ' ') tokenLen++;
        Square target;
        if (tokenLen >= 3) memcpy(squareToken, cursor, 3);
        char marker = tokenLen == 4 ? cursor[3] : '\0';
        bool markerOk = tokenLen == 3
            || (tokenLen == 4 && (marker == '^' || marker == 'v' || marker == '>' || marker == '<'));
        if (markerOk && moveDecodeSquare(squareToken, &target)) {
            board.hasEnPassantTarget = true;
            board.enPassantTarget = target;
            if (tokenLen == 4) {
                board.hasEnPassantFacing = true;
                board.enPassantFacing = facingFromChar(marker);
            }
        }
    }

    // The parse above mixes boardSetSquare calls (which maintain derived state) with
    // direct field writes (moved markers/ep/sideToMove -- which don't), so finish with
    // one authoritative full recompute before the canonical string is built.
    boardRecomputeDerivedState(&board);
    boardRefreshPosition(&board);
    return board;
}
