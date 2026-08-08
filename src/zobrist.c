#include "zobrist.h"

#include <stdlib.h>

static uint64_t PIECE_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE][6][2];
static uint64_t PAWN_FACING_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE][4];
static uint64_t CASTLING_KEYS[16];
static uint64_t EN_PASSANT_KEYS[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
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
                EN_PASSANT_KEYS[face][row][col] = randomKey();
            }
        }
    }
    for (int i = 0; i < 16; i++) CASTLING_KEYS[i] = randomKey();
    SIDE_TO_MOVE_KEY = randomKey();
    MOVE_OWED_KEY = randomKey();
    TURN_OWED_KEY = randomKey();
}

static int castlingIndex(CastlingRights rights) {
    int index = 0;
    if (rights.whiteKingside) index |= 1;
    if (rights.whiteQueenside) index |= 2;
    if (rights.blackKingside) index |= 4;
    if (rights.blackQueenside) index |= 8;
    return index;
}

uint64_t zobristHash(const CubeBoard *board) {
    uint64_t hash = 0;

    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                BoardSquare square = boardGetSquare(board, (Square){face, row, col});
                if (!square.occupied) continue;
                hash ^= PIECE_KEYS[faceIndex][row][col][square.type][square.color];
                if (square.type == PIECE_PAWN) {
                    hash ^= PAWN_FACING_KEYS[faceIndex][row][col][square.facing];
                }
            }
        }
    }

    hash ^= CASTLING_KEYS[castlingIndex(board->castling)];
    if (board->hasEnPassantTarget) {
        Square ep = board->enPassantTarget;
        hash ^= EN_PASSANT_KEYS[ep.face][ep.row][ep.col];
    }
    if (board->sideToMove == COLOR_BLACK) hash ^= SIDE_TO_MOVE_KEY;
    if (board->moveOwed) hash ^= MOVE_OWED_KEY;
    if (board->turnOwed) hash ^= TURN_OWED_KEY;

    return hash;
}
