/* Per-size smoke test, including the start-position safeguard. Run with:
 *   make smoke BOARD_SIZE=<n>
 *
 * The test fixtures in tests/ use 8x8 positions, so this is what exercises every other
 * size: parse the size's start position, generate legal moves, play a full turn,
 * search, re-encode, and assert the start is not already decided.
 *
 * The start positions here are the platform's (apps/web/src/mock/mockGame.ts and
 * apps/api/src/games.rs's START_POSITION_*). Black is the image of White under a
 * 180-degree rotation about the x axis -- the same symmetry the 8x8x8 start follows.
 * 2x2 is deliberately absent: a knight has no legal move on a 2x2 face and a single
 * layer turn moves half the board, so the variant is not offered.
 *
 * Board size 8 also runs here even though `make test` covers it, so the start-position
 * safeguard applies uniformly to every shipped size. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board.h"
#include "move.h"
#include "movegen.h"
#include "search.h"
#include "tt.h"
#include "zobrist.h"

/* START_SAFEGUARD_DEPTH is the depth at which the start must show no forced king
 * capture for either side (a forced capture reports |eval| >= MATE_BOUND). Depth 4 is
 * two full turns, the minimum bar; deeper is stronger. The values are the deepest that
 * stay cheap on CI (measured on an M5: 3 = 0.2s at 6, 4 = 6.5s at 6, 5 = 0.5s at 6,
 * 6 = 8.1s at 6, 7 = 1.9s at 5, 8 = 3.5s at 5). Raise one only after re-measuring. */
#if BOARD_SIZE == 3
static const char *START =
    "nbq/3/3:NBQ/3/3:3/3/RNK:knr/3/3:3/3/3:3/3/3 w - -";
static const char *BACK_RANK = "RNK";
#define START_SAFEGUARD_DEPTH 6
#elif BOARD_SIZE == 4
static const char *START =
    "4/4/4/4:4/4/4/4:4/4/P^P^P^P^/RQKR:rkqr/pvpvpvpv/4/4:4/4/4/4:4/4/4/4 w - -";
static const char *BACK_RANK = "RQKR";
#define START_SAFEGUARD_DEPTH 6
#elif BOARD_SIZE == 5
static const char *START =
    "5/5/5/5/5:5/5/5/5/5:5/5/5/P^P^P^P^P^/RNBQK:kqbnr/pvpvpvpvpv/5/5/5:5/5/5/5/5:"
    "5/5/5/5/5 w - -";
static const char *BACK_RANK = "RNBQK";
#define START_SAFEGUARD_DEPTH 6
#elif BOARD_SIZE == 6
static const char *START =
    "6/6/6/6/6/6:6/6/6/6/6/6:6/6/6/6/P^P^P^P^P^P^/RNQKNR:rnqknr/pvpvpvpvpvpv/6/6/6/6:"
    "6/6/6/6/6/6:6/6/6/6/6/6 w - -";
static const char *BACK_RANK = "RNQKNR";
#define START_SAFEGUARD_DEPTH 6
#elif BOARD_SIZE == 7
static const char *START =
    "7/7/7/7/7/7/7:7/7/7/7/7/7/7:7/7/7/7/7/P^P^P^P^P^P^P^/RNBKQNR:"
    "rnqkbnr/pvpvpvpvpvpvpv/7/7/7/7/7:7/7/7/7/7/7/7:7/7/7/7/7/7/7 w - -";
static const char *BACK_RANK = "RNBKQNR";
#define START_SAFEGUARD_DEPTH 5
#elif BOARD_SIZE == 8
static const char *START =
    "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBKQBNR:"
    "rnbqkbnr/pvpvpvpvpvpvpvpv/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQkq -";
static const char *BACK_RANK = "RNBKQBNR";
#define START_SAFEGUARD_DEPTH 5
#else
#error "smoke.c covers BOARD_SIZE 3..8 (2x2 is not a shipped variant)"
#endif

static int failCount = 0;
#define CHECK(cond, msg)                     \
    do {                                     \
        if (!(cond)) {                       \
            printf("FAIL: %s\n", msg);       \
            failCount++;                     \
        } else {                             \
            printf("ok: %s\n", msg);         \
        }                                    \
    } while (0)

/* Guard against a start position that is already decided. The engine reports a forced
 * king capture as |eval| >= MATE_BOUND (see search.h), so a sane start must stay below
 * it. This is the test that catches a rule or evaluation change silently turning one of
 * the small boards into "White wins on turn one". */
static void checkStartIsNotDecided(void) {
    CubeBoard board = boardFromPosition(START);
    /* Cold table: an unrelated earlier search in this process changes move ordering,
     * so without this the same assertion costs wildly different times run to run. */
    clearTranspositionTable();
    SearchResult result = performSearch(&board, START_SAFEGUARD_DEPTH);
    char notation[16];
    moveToNotation(&result.bestMove, notation);
    printf("start safeguard: depth %d best %s eval %d (%ld nodes, %ldms)\n", result.completedDepth,
           notation, result.evaluationCentipawns, result.nodesSearched, result.timeMs);
    CHECK(result.completedDepth == START_SAFEGUARD_DEPTH, "start safeguard search completed its depth");
    CHECK(result.evaluationCentipawns > -MATE_BOUND && result.evaluationCentipawns < MATE_BOUND,
          "start position has no forced king capture for either side");
}

int main(void) {
    initZobrist();
    printf("BOARD_SIZE=%d\n", BOARD_SIZE);

    CubeBoard board = boardFromPosition(START);
    CHECK(board.hasKing[0] && board.hasKing[1], "both kings parsed");
#if BOARD_SIZE == 8
    CHECK(board.castling.whiteKingside, "size 8 keeps castling rights");
#else
    CHECK(!board.castling.whiteKingside && !board.castling.blackQueenside, "no castling rights below size 8");
#endif
    boardRefreshPosition(&board);
    CHECK(strstr(board.position, BACK_RANK) != NULL, "canonical re-encoding keeps the back rank");

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);
    printf("legal half-actions from the start: %d\n", count);
    CHECK(count > 0, "legal moves exist");

    int pieceMoves = 0, turns = 0, doubleSteps = 0;
    char notation[16];
    for (int i = 0; i < count; i++) {
        if (moves[i].kind == MOVE_KIND_PIECE) {
            pieceMoves++;
            Square from = moveFromSquare(&moves[i]);
            Square to = moveToSquare(&moves[i]);
            if (boardGetSquare(&board, from).type == PIECE_PAWN &&
                (abs(to.row - from.row) == 2 || abs(to.col - from.col) == 2))
                doubleSteps++;
        } else {
            turns++;
            moveToNotation(&moves[i], notation);
            if (notation[0] == 'M' || notation[0] == 'E' || notation[0] == 'S') {
                int digit = notation[1] - '0';
                if (digit < 1 || digit > BOARD_SIZE - 2) {
                    printf("FAIL: inner turn depth out of range: %s\n", notation);
                    failCount++;
                }
            }
        }
    }
    printf("piece moves: %d, layer turns: %d\n", pieceMoves, turns);
    CHECK(pieceMoves > 0, "white has piece moves");
    CHECK(turns == 12 + 6 * (BOARD_SIZE - 2), "12 outer + 6*(size-2) inner single-layer turns, no 180s");
    CHECK(BOARD_SIZE >= 6 || doubleSteps == 0, "no pawn double step below size 6");

    /* Play white's first piece move, then a white layer turn, confirm the side flip. */
    for (int i = 0; i < count; i++) {
        if (moves[i].kind == MOVE_KIND_PIECE) {
            moveToNotation(&moves[i], notation);
            printf("applying piece move: %s\n", notation);
            applyMoveToBoard(&board, &moves[i]);
            break;
        }
    }
    CHECK(board.sideToMove == COLOR_WHITE && !board.moveOwed && board.turnOwed, "after piece move, turn still owed");

    Move turnMoves[MAX_LEGAL_MOVES];
    int turnCount = generateLegalMoves(&board, turnMoves, MAX_LEGAL_MOVES);
    CHECK(turnCount == 12 + 6 * (BOARD_SIZE - 2), "only layer turns are legal mid-turn");
    for (int i = 0; i < turnCount; i++) {
        if (turnMoves[i].kind == MOVE_KIND_LAYER_TURN) {
            moveToNotation(&turnMoves[i], notation);
            printf("applying layer turn: %s\n", notation);
            applyMoveToBoard(&board, &turnMoves[i]);
            break;
        }
    }
    CHECK(board.sideToMove == COLOR_BLACK && board.moveOwed && board.turnOwed, "full turn passes to black");

    SearchResult result = performSearch(&board, 3);
    moveToNotation(&result.bestMove, notation);
    printf("depth-3 best: %s eval %d nodes %ld time %ldms\n", notation, result.evaluationCentipawns,
           result.nodesSearched, result.timeMs);
    CHECK(result.nodesSearched > 0, "search ran");

    boardRefreshPosition(&board);
    CubeBoard reparsed = boardFromPosition(board.position);
    CHECK(reparsed.hash == board.hash, "position string round-trips (equal zobrist hash)");

    checkStartIsNotDecided();

    printf(failCount == 0 ? "\nSMOKE PASS\n" : "\nSMOKE FAIL (%d)\n", failCount);
    return failCount == 0 ? 0 : 1;
}
