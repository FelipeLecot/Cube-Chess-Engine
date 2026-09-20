#include "evaluation.h"

#include "attacks.h"
#include "movegen.h"
#include "piece_moves.h"

/* Indexed by PieceType (PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING). King contributes 0 --
 * it's never actually captured in a legal position, so it would only ever add a
 * constant offset that cancels out between the two sides. */
static const int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 0 };

/* Centipawns per pseudo-legal move of mobility difference. Deliberately small
 * relative to PIECE_VALUES -- a tiebreaker between otherwise-close positions (most
 * importantly: between different CUBE TURN choices, which never change material and
 * would otherwise score nearly identically), not a term that should ever outweigh
 * being up a piece. */
#define MOBILITY_WEIGHT 2

/* King safety: per attacked square around a king, weighted by the LEAST valuable
 * attacker on that square (squareAttackerType). A pawn attacking next to the king is
 * a real but modest nuisance; the same square hit by a queen usually means mate nets
 * are close -- so exposure scales with attacker value instead of counting every
 * attacked square equally. Indexed by PieceType; king attackers (weight 2) are the
 * mildest signal of all. */
static const int KING_EXPOSURE_BY_ATTACKER[6] = { 4, 6, 6, 8, 10, 2 };

/* 0 at a face's edge, growing toward the center (rows/cols 3 and 4 tie at the top for
 * the even BOARD_SIZE=8; for other even sizes the two center rows/cols tie the same
 * way) -- neighbors 2 points apart. */
int evalCenterBonus(int row, int col) {
    int half = (BOARD_SIZE + 1) / 2;
    int rowDistanceFromCenter = row < half ? row : (BOARD_SIZE - 1) - row;
    int colDistanceFromCenter = col < half ? col : (BOARD_SIZE - 1) - col;
    return (rowDistanceFromCenter + colDistanceFromCenter) * 2;
}

int evalPieceValue(PieceType type) {
    return PIECE_VALUES[type];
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

/* Sum over the king's own square plus its 8 adjacent squares of an attacker-weighted
 * exposure score -- a cheap king-safety proxy that doesn't require checking full
 * move-legality for every possible king escape square. */
static int kingExposure(const CubeBoard *board, Square kingSquare, PieceColor byColor) {
    int exposed = 0;
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            int row = kingSquare.row + dr;
            int col = kingSquare.col + dc;
            if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) continue;
            int attackerType = squareAttackerType(board, (Square){kingSquare.face, row, col}, byColor);
            if (attackerType >= 0) exposed += KING_EXPOSURE_BY_ATTACKER[attackerType];
        }
    }
    return exposed;
}

int evaluatePosition(const CubeBoard *board) {
    /* Material + piece-square come from the incrementally maintained counters (see
     * board.h) instead of rescanning the whole board -- boardSetSquare keeps them in
     * sync with the hash. */
    int score = (board->materialScore[COLOR_WHITE] + board->pstScore[COLOR_WHITE])
        - (board->materialScore[COLOR_BLACK] + board->pstScore[COLOR_BLACK]);

    int whiteMobility = mobilityScore(board, COLOR_WHITE);
    int blackMobility = mobilityScore(board, COLOR_BLACK);
    score += (whiteMobility - blackMobility) * MOBILITY_WEIGHT;

    if (board->hasKing[COLOR_WHITE]) score -= kingExposure(board, board->kingSquare[COLOR_WHITE], COLOR_BLACK);
    if (board->hasKing[COLOR_BLACK]) score += kingExposure(board, board->kingSquare[COLOR_BLACK], COLOR_WHITE);

    return (board->sideToMove == COLOR_WHITE) ? score : -score;
}

/* Material + piece-square only -- no mobility movegen, no exposure scans. Used to be
 * quiescence's stand-pat, but that silently removed the full eval's king-safety and
 * mobility terms from the search entirely (evaluatePosition had no remaining caller),
 * so a horizon whose king was about to be captured scored like a safe one. Retained as
 * the material-only reference the unit tests pin the counters against; quiescence now
 * calls the full evaluatePosition. */
int evaluatePositionLight(const CubeBoard *board) {
    int score = (board->materialScore[COLOR_WHITE] + board->pstScore[COLOR_WHITE])
        - (board->materialScore[COLOR_BLACK] + board->pstScore[COLOR_BLACK]);
    return (board->sideToMove == COLOR_WHITE) ? score : -score;
}
