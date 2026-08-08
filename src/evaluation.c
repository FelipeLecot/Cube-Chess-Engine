#include "evaluation.h"

#include "attacks.h"
#include "movegen.h"
#include "piece_moves.h"

/* Indexed by PieceType (PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING). King contributes 0 --
 * it's never actually captured in a legal position, so it would only ever add a
 * constant offset that cancels out between the two sides. */
static const int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 0 };

/* Centipawns per pseudo-legal move of mobility difference, and per attacked square
 * around a king. Deliberately small relative to PIECE_VALUES -- these are tiebreakers
 * between otherwise-close positions (most importantly: between different CUBE TURN
 * choices, which never change material and would otherwise score nearly identically),
 * not terms that should ever outweigh being up a piece. */
#define MOBILITY_WEIGHT 2
#define KING_EXPOSURE_WEIGHT 8

/* 0 at a face's edge, growing toward the (nonexistent, since 8 is even) center --
 * rows/cols 3 and 4 both score the highest, 2 points apart from their neighbors. */
static int centerBonus(int row, int col) {
    int rowDistanceFromCenter = row < 4 ? row : 7 - row;
    int colDistanceFromCenter = col < 4 ? col : 7 - col;
    return (rowDistanceFromCenter + colDistanceFromCenter) * 2;
}

/* Pseudo-legal move count as a mobility proxy -- generatePieceMoves, not
 * generateLegalMoves, deliberately: full check-legal filtering copies the board and
 * re-runs movegen once per candidate move (see movegen.c), and evaluatePosition runs
 * at every leaf a depth-3+ search visits, for BOTH colors -- that cost isn't
 * affordable here. Pseudo-legal mobility is a coarser signal (doesn't know a move
 * might expose its own king) but cheap enough to actually use as a tiebreaker. */
static int mobilityScore(const CubeBoard *board, PieceColor color) {
    Move moves[MAX_LEGAL_MOVES];
    return generatePieceMoves(board, color, moves, MAX_LEGAL_MOVES);
}

/* How many of a king's own square plus its 8 adjacent squares `byColor` attacks -- a
 * cheap king-safety proxy that doesn't require checking full move-legality for every
 * possible king escape square. */
static int kingExposure(const CubeBoard *board, Square kingSquare, PieceColor byColor) {
    int exposed = 0;
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            int row = kingSquare.row + dr;
            int col = kingSquare.col + dc;
            if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) continue;
            if (squareIsAttacked(board, (Square){kingSquare.face, row, col}, byColor)) exposed++;
        }
    }
    return exposed;
}

int evaluatePosition(const CubeBoard *board) {
    int score = 0;
    Square whiteKingSquare = {0};
    Square blackKingSquare = {0};
    bool foundWhiteKing = false;
    bool foundBlackKing = false;

    // Material + piece-square bonus, one pass over every square -- also records each
    // king's square along the way so kingExposure below doesn't need its own scan.
    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                BoardSquare square = boardGetSquare(board, (Square){face, row, col});
                if (!square.occupied) continue;

                int value = PIECE_VALUES[square.type] + centerBonus(row, col);
                score += (square.color == COLOR_WHITE) ? value : -value;

                if (square.type == PIECE_KING) {
                    if (square.color == COLOR_WHITE) {
                        whiteKingSquare = (Square){face, row, col};
                        foundWhiteKing = true;
                    } else {
                        blackKingSquare = (Square){face, row, col};
                        foundBlackKing = true;
                    }
                }
            }
        }
    }

    int whiteMobility = mobilityScore(board, COLOR_WHITE);
    int blackMobility = mobilityScore(board, COLOR_BLACK);
    score += (whiteMobility - blackMobility) * MOBILITY_WEIGHT;

    if (foundWhiteKing) score -= kingExposure(board, whiteKingSquare, COLOR_BLACK) * KING_EXPOSURE_WEIGHT;
    if (foundBlackKing) score += kingExposure(board, blackKingSquare, COLOR_WHITE) * KING_EXPOSURE_WEIGHT;

    return (board->sideToMove == COLOR_WHITE) ? score : -score;
}
