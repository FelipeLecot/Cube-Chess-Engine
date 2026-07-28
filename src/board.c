#include "board.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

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
}

void boardRefreshPosition(CubeBoard *board) {
    encodePosition(board, board->position, sizeof(board->position));
}

CubeBoard boardFromPosition(const char *position) {
    CubeBoard board;
    memset(&board, 0, sizeof(board));
    board.sideToMove = COLOR_WHITE;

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

    boardRefreshPosition(&board);
    return board;
}
