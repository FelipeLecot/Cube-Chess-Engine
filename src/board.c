#include "board.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

#include "move.h"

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

void boardSetSquare(CubeBoard *board, Square square, BoardSquare value) {
    board->squares[square.face][square.row][square.col] = value;
}

void boardClearSquare(CubeBoard *board, Square square) {
    BoardSquare empty = {0};
    board->squares[square.face][square.row][square.col] = empty;
}

static const Face FACE_ORDER[BOARD_FACE_COUNT] = { FACE_U, FACE_D, FACE_F, FACE_B, FACE_L, FACE_R };

Square castlingKingHomeSquare(PieceColor color) {
    return color == COLOR_WHITE ? (Square){FACE_F, 0, 4} : (Square){FACE_B, 7, 4};
}

Square castlingRookHomeSquare(PieceColor color, bool kingside) {
    if (color == COLOR_WHITE) return kingside ? (Square){FACE_F, 0, 7} : (Square){FACE_F, 0, 0};
    return kingside ? (Square){FACE_B, 7, 7} : (Square){FACE_B, 7, 0};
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
    // castling = {0} (no rights) and hasEnPassantTarget = false (no target) already
    // hold from the memset above -- the "- -" default for omitted trailing tokens.
    board.moveOwed = true;
    board.turnOwed = true;

    if (position == NULL) {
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
                if (c >= '1' && c <= '8') {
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
                    if (type == PIECE_PAWN && *cursor != '\0') {
                        facing = facingFromChar(*cursor);
                        cursor++;
                    }
                    boardSetSquare(&board, (Square){face, row, col}, (BoardSquare){true, type, color, facing});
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

    while (*cursor == ' ') cursor++;
    if (*cursor != '\0' && *cursor != '-') {
        Square target;
        if (moveDecodeSquare(cursor, &target)) {
            board.hasEnPassantTarget = true;
            board.enPassantTarget = target;
        }
    }

    boardRefreshPosition(&board);
    return board;
}
