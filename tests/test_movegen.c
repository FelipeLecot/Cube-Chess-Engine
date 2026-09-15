#include <string.h>

#include "test_framework.h"
#include "../src/attacks.h"
#include "../src/board.h"
#include "../src/movegen.h"

static bool hasMoveTo(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (testMoveIs(&moves[i], notation)) return true;
    }
    return false;
}

void runMovegenTests(void) {
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBQKBNR:"
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);

    TEST_ASSERT(count > 48, "a real starting-ish position has more than just the 48 turn moves");
    TEST_ASSERT(hasMoveTo(moves, count, "U"), "generateLegalMoves includes turn notations");
    TEST_ASSERT(hasMoveTo(moves, count, "Fe2e3"), "generateLegalMoves includes pseudo-legal piece moves");

    int fitCount = generateLegalMoves(&board, moves, 3);
    TEST_ASSERT_EQ_INT(fitCount, 3, "generateLegalMoves respects maxMoves");

    // Capture-the-king rules (see movegen.h): check never blocks a move, at either
    // half-action of a turn. A move that leaves (or puts) the mover's own king in
    // check is fully legal -- it's simply risky, since the opponent can capture the
    // exposed king next. This used to be filtered at the turn-completing half only;
    // now it isn't filtered at all, at either half.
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
        "first half-action: an unrelated pawn push is legal even though check is unresolved");
    TEST_ASSERT(hasMoveTo(firstHalf, firstHalfCount, "Fd4f5"),
        "first half-action: a non-blocking knight move is legal too");

    checkBoard.moveOwed = true;
    checkBoard.turnOwed = false; // second, turn-completing half-action is a piece move
    Move secondHalf[MAX_LEGAL_MOVES];
    int secondHalfCount = generateLegalMoves(&checkBoard, secondHalf, MAX_LEGAL_MOVES);
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fa4a5"),
        "second half-action: an unrelated pawn push that leaves the king in check is STILL legal");
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fd4f5"),
        "second half-action: a non-blocking knight move is still legal");
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fd4e6"),
        "second half-action: a knight move that blocks the check is (obviously) still legal too");
    TEST_ASSERT(hasMoveTo(secondHalf, secondHalfCount, "Fe1d1"),
        "second half-action: moving the king off the attacked file is still legal");

    // A classic checkmate SHAPE (king boxed in, attacked queen adjacent) is no longer
    // remotely restrictive under capture-the-king rules: the king can walk right up to
    // an attacking piece and capture it, something standard "can't capture into check"
    // chess would forbid. This is the mechanism the whole rule change is for -- see
    // test_search.c's game-over tests for what happens when a king ISN'T rescued.
    CubeBoard cornerBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&cornerBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&cornerBoard, (Square){FACE_F, 1, 1}, (BoardSquare){true, PIECE_QUEEN, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&cornerBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_BISHOP, COLOR_BLACK, FACING_POS_ROW});
    boardRefreshPosition(&cornerBoard);
    cornerBoard.moveOwed = true;
    cornerBoard.turnOwed = false;
    Move cornerMoves[MAX_LEGAL_MOVES];
    int cornerMoveCount = generateLegalMoves(&cornerBoard, cornerMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT(hasMoveTo(cornerMoves, cornerMoveCount, "Fa1b2"),
        "the boxed-in king can capture the adjacent queen -- capturing into an attacked square is legal now");

    // Truly zero legal moves (the rare draw edge case -- see search.c's negamax and
    // engine_ops.c's addGameOverField): a king plus three pawns packed into a corner,
    // each individually immobile (off-board pushes/captures or blocked by a
    // same-color neighbor), with no cube turn available to escape (turnOwed false).
    // Not a check-related trap -- none of these pieces is even attacked.
    CubeBoard stuckBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&stuckBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&stuckBoard, (Square){FACE_F, 0, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_NEG_ROW});
    boardSetSquare(&stuckBoard, (Square){FACE_F, 1, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_NEG_COL});
    boardSetSquare(&stuckBoard, (Square){FACE_F, 1, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_NEG_ROW});
    boardRefreshPosition(&stuckBoard);
    stuckBoard.moveOwed = true;
    stuckBoard.turnOwed = false;
    TEST_ASSERT(!kingInCheck(&stuckBoard, COLOR_WHITE), "sanity check: the stuck-board king isn't even in check");
    Move noMoves[MAX_LEGAL_MOVES];
    int noMoveCount = generateLegalMoves(&stuckBoard, noMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT_EQ_INT(noMoveCount, 0,
        "a side with genuinely zero legal moves anywhere (not a check trap) returns zero moves, not a crash");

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
    TEST_ASSERT_EQ_INT(onlyTurnCount, 48, "when only turnOwed is set, exactly the 48 turn notations are generated");
    TEST_ASSERT(!hasMoveTo(onlyTurnMoves, onlyTurnCount, "Fe2e3"),
        "when only turnOwed is set, no piece moves are generated");
}
