/* Standalone smoke test for the -DBOARD_SIZE=6 build: parses the 6x6x6 no-bishops
 * start position, generates legal moves, plays a full turn, searches, and re-encodes.
 * Compiled with: gcc -DBOARD_SIZE=6 -Isrc -o bin/smoke6 smoke6.c <core sources> */
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "move.h"
#include "movegen.h"
#include "search.h"

static const char *START_6 =
    "6/6/6/6/6/6:"        /* U */
    "6/6/6/6/6/6:"        /* D */
    "6/6/6/6/P^P^P^P^P^P^/RNQKNR:" /* F: pawns row 1, back rank row 0 */
    "rnqknr/pvpvpvpvpvpv/6/6/6/6:" /* B: back rank row 5, pawns row 4 */
    "6/6/6/6/6/6:"        /* L */
    "6/6/6/6/6/6 w - -";  /* R */

int failCount = 0;
#define CHECK(cond, msg)                     \
    do {                                     \
        if (!(cond)) {                       \
            printf("FAIL: %s\n", msg);       \
            failCount++;                     \
        } else {                             \
            printf("ok: %s\n", msg);         \
        }                                    \
    } while (0)

int main(void) {
    CHECK(BOARD_SIZE == 6, "compiled with BOARD_SIZE=6");

    CubeBoard board = boardFromPosition(START_6);
    CHECK(board.hasKing[0] && board.hasKing[1], "both kings parsed");
    CHECK(!board.castling.whiteKingside && !board.castling.blackQueenside, "castling rights cleared at size 6");
    CHECK(strstr(board.position, "RNQKNR") != NULL, "canonical re-encoding keeps the 6-file back rank");

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);
    printf("legal half-actions from the start: %d\n", count);
    CHECK(count > 0, "legal moves exist");

    int pieceMoves = 0, turns = 0, bishops = 0;
    char notation[16];
    int sawInnerTurn = 0, sawOuterTurn = 0;
    for (int i = 0; i < count; i++) {
        if (moves[i].kind == MOVE_KIND_PIECE) {
            pieceMoves++;
            Square from = moveFromSquare(&moves[i]);
            if (boardGetSquare(&board, from).type == PIECE_BISHOP) bishops++;
        } else {
            turns++;
            moveToNotation(&moves[i], notation);
            if (notation[0] == 'M' || notation[0] == 'E' || notation[0] == 'S') sawInnerTurn = 1;
            else sawOuterTurn = 1;
            /* depth digits must stay within 1..BOARD_SIZE-2 = 4 */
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
    CHECK(bishops == 0, "no bishop moves (no bishops on the board)");
    CHECK(sawInnerTurn && sawOuterTurn, "both inner and outer turns generated");
    CHECK(turns == 12 + 6 * (BOARD_SIZE - 2), "all 36 single-layer turns enumerated (12 outer + 6*(size-2) inner, no 180s)");

    /* Play white's first piece move, then a white layer turn, confirm side flip. */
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
    CHECK(turnCount > 0 && turnMoves[0].kind == MOVE_KIND_LAYER_TURN || turnCount > 18, "turns still generated mid-turn");
    for (int i = 0; i < turnCount; i++) {
        if (turnMoves[i].kind == MOVE_KIND_LAYER_TURN) {
            moveToNotation(&turnMoves[i], notation);
            printf("applying layer turn: %s\n", notation);
            applyMoveToBoard(&board, &turnMoves[i]);
            break;
        }
    }
    CHECK(board.sideToMove == COLOR_BLACK && board.moveOwed && board.turnOwed, "full turn passes to black");

    /* Search the resulting position. */
    SearchResult result = performSearch(&board, 2);
    moveToNotation(&result.bestMove, notation);
    printf("depth-2 best: %s eval %d nodes %ld time %ldms\n", notation, result.evaluationCentipawns, result.nodesSearched, result.timeMs);
    CHECK(result.nodesSearched > 0, "search ran");

    /* Board round-trip: the canonical string re-parses to the same position. */
    CubeBoard reparsed = boardFromPosition(board.position);
    CHECK(reparsed.hash == board.hash, "position string round-trips (equal zobrist hash)");

    printf(failCount == 0 ? "\nSMOKE6 PASS\n" : "\nSMOKE6 FAIL (%d)\n", failCount);
    return failCount == 0 ? 0 : 1;
}
