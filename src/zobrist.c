#include "zobrist.h"

#include <stdlib.h>

#include "attacks.h"

static uint64_t PIECE_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE][6][2];
static uint64_t PAWN_FACING_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE][4];
static uint64_t MOVED_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
static uint64_t CASTLING_KEYS[16];
static uint64_t EN_PASSANT_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
static uint64_t EN_PASSANT_FACING_KEYS[4];
static uint64_t SIDE_TO_MOVE_KEY;
static uint64_t MOVE_OWED_KEY;
static uint64_t TURN_OWED_KEY;

/* rand() alone only yields ~15 bits per call (RAND_MAX is commonly 0x7fff) -- not
 * enough entropy for a 64-bit key on its own, so this folds five calls together. Not
 * seeded with time/entropy: deterministic keys across runs are fine here (nothing
 * about Zobrist hashing requires unpredictability, just enough spread to avoid
 * collisions in practice) and are actually convenient for reproducible test runs. */
static uint64_t randomKey(void) {
    uint64_t key = 0;
    for (int i = 0; i < 5; i++) {
        key = (key << 15) ^ (uint64_t)(rand() & 0x7fff);
    }
    return key;
}

void initZobrist(void) {
    initAttackTables(); // shared init hook -- see attacks.h

    for (int face = 0; face < BOARD_FACE_COUNT; face++) {
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                for (int type = 0; type < 6; type++) {
                    for (int color = 0; color < 2; color++) {
                        PIECE_KEYS[face][row][col][type][color] = randomKey();
                    }
                }
                for (int facing = 0; facing < 4; facing++) {
                    PAWN_FACING_KEYS[face][row][col][facing] = randomKey();
                }
                MOVED_KEYS[face][row][col] = randomKey();
                EN_PASSANT_KEYS[face][row][col] = randomKey();
            }
        }
    }
    for (int i = 0; i < 16; i++) CASTLING_KEYS[i] = randomKey();
    SIDE_TO_MOVE_KEY = randomKey();
    MOVE_OWED_KEY = randomKey();
    TURN_OWED_KEY = randomKey();
    // Drawn last so every earlier key keeps its value.
    for (int facing = 0; facing < 4; facing++) EN_PASSANT_FACING_KEYS[facing] = randomKey();
}

uint64_t zobristSquareKey(Face face, int row, int col, PieceType type, PieceColor color) {
    return PIECE_KEYS[face][row][col][type][color];
}

uint64_t zobristPawnFacingKey(Face face, int row, int col, Facing facing) {
    return PAWN_FACING_KEYS[face][row][col][facing];
}

uint64_t zobristMovedKey(Face face, int row, int col) {
    return MOVED_KEYS[face][row][col];
}

static int castlingIndex(CastlingRights rights) {
    int index = 0;
    if (rights.whiteKingside) index |= 1;
    if (rights.whiteQueenside) index |= 2;
    if (rights.blackKingside) index |= 4;
    if (rights.blackQueenside) index |= 8;
    return index;
}

int zobristCastlingIndex(const CastlingRights *rights) {
    return castlingIndex(*rights);
}

uint64_t zobristCastlingKey(int index) {
    return CASTLING_KEYS[index];
}

uint64_t zobristEnPassantKey(Face face, int row, int col) {
    return EN_PASSANT_KEYS[face][row][col];
}

uint64_t zobristEnPassantFacingKey(Facing facing) {
    return EN_PASSANT_FACING_KEYS[facing];
}

uint64_t zobristSideToMoveKey(void) {
    return SIDE_TO_MOVE_KEY;
}

uint64_t zobristMoveOwedKey(void) {
    return MOVE_OWED_KEY;
}

uint64_t zobristTurnOwedKey(void) {
    return TURN_OWED_KEY;
}

uint64_t zobristHash(const CubeBoard *board) {
    return board->hash;
}

void zobristRecomputeBoardHash(CubeBoard *board) {
    // The full rebuild lives in board.c's single-pass recompute (it also refreshes
    // the material/pst/king derived state) -- one implementation, two entry points.
    boardRecomputeDerivedState(board);
}
