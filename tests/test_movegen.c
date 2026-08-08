#include <string.h>

#include "test_framework.h"
#include "../src/attacks.h"
#include "../src/board.h"
#include "../src/movegen.h"

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (strcmp(moves[i].notation, notation) == 0) return true;
    }
    return false;
}

void runMovegenTests(void) {
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBQKBNR:"
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);

    TEST_ASSERT(count > 72, "a real starting-ish position has more than just the 72 turn moves");
    TEST_ASSERT(hasMoveTo(moves, count, "U"), "generateLegalMoves includes turn notations");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "generateLegalMoves includes pseudo-legal piece moves");

    int fitCount = generateLegalMoves(&board, moves, 3);
    TEST_ASSERT_EQ_INT(fitCount, 3, "generateLegalMoves respects maxMoves");

    // Check-legality is only filtered at the turn-completing half-action (Phase 2):
    // a fresh turn's first half-action is unrestricted (may transiently leave the
    // mover's own king in check), but the second, turn-completing half-action must
    // not leave the king in check.
    CubeBoard checkBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&checkBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&checkBoard, (Square){FACE_F, 7, 4}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&checkBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_KNIGHT, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&checkBoard, (Square){FACE_F, 3, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardRefreshPosition(&checkBoard);
    TEST_ASSERT(kingInCheck(&checkBoard, COLOR_WHITE), "white king starts in check from the rook down the e-file");

    checkBoard.moveOwed = true;
    checkBoard.turnOwed = true; // first half of a fresh turn
    Move firstHalf[MAX_LEGAL_MOVES];
    int firstHalfCount = generateLegalMoves(&checkBoard, firstHalf, MAX_LEGAL_MOVES);
    TEST_ASSERT(hasMoveTo(firstHalf, firstHalfCount, "Fa4a5"),
        "first half-action is unfiltered: an unrelated pawn push is allowed even though check is still unresolved");
    TEST_ASSERT(hasMoveTo(firstHalf, firstHalfCount, "Fd4f5"),
        "first half-action is unfiltered: a non-blocking knight move is allowed too");

    checkBoard.moveOwed = true;
    checkBoard.turnOwed = false; // second, turn-completing half-action is a piece move
    Move secondHalf[MAX_LEGAL_MOVES];
    int secondHalfCount = generateLegalMoves(&checkBoard, secondHalf, MAX_LEGAL_MOVES);
    TEST_ASSERT(!hasMoveTo(secondHalf, secondHalfCount, "Fa4a5"),
        "second half-action is filtered: an unrelated pawn push that leaves the king in check is rejected");
    TEST_ASSERT(!hasMoveTo(secondHalf, secondHalfCount, "Fd4f5"),
        "second half-action is filtered: a non-blocking knight move is rejected");
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fd4e6"),
        "second half-action is filtered: a knight move that blocks the check is kept");
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fe1d1"),
        "second half-action is filtered: moving the king off the attacked file is kept");

    // A position with zero legal second-half completions filters down to nothing,
    // without crashing (Phase 2's design explicitly allows a player to trap
    // themselves this way -- see gameStore.ts's undoHalfTurn, Phase 5).
    CubeBoard matedBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&matedBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&matedBoard, (Square){FACE_F, 1, 1}, (BoardSquare){true, PIECE_QUEEN, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&matedBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_BISHOP, COLOR_BLACK, FACING_POS_ROW});
    boardRefreshPosition(&matedBoard);
    matedBoard.moveOwed = true;
    matedBoard.turnOwed = false;
    Move noMoves[MAX_LEGAL_MOVES];
    int noMoveCount = generateLegalMoves(&matedBoard, noMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT_EQ_INT(noMoveCount, 0, "a boxed-in king with no legal completion returns zero moves, not a crash");

    // moveOwed/turnOwed gate which kind of move generatePseudoLegalMoves (and hence
    // generateLegalMoves) emits.
    board.moveOwed = true;
    board.turnOwed = false;
    Move onlyPieceMoves[MAX_LEGAL_MOVES];
    int onlyPieceCount = generateLegalMoves(&board, onlyPieceMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT(onlyPieceCount > 0 && !hasMoveTo(onlyPieceMoves, onlyPieceCount, "U"),
        "when only moveOwed is set, no turn notations are generated");

    board.moveOwed = false;
    board.turnOwed = true;
    Move onlyTurnMoves[MAX_LEGAL_MOVES];
    int onlyTurnCount = generateLegalMoves(&board, onlyTurnMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT_EQ_INT(onlyTurnCount, 72, "when only turnOwed is set, exactly the 72 turn notations are generated");
    TEST_ASSERT(!hasMoveTo(onlyTurnMoves, onlyTurnCount, "Fe2e3"),
        "when only turnOwed is set, no piece moves are generated");
}
