#include <string.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/move.h"
#include "../src/movegen.h"
#include "../src/search.h"
#include "../src/tt.h"
#include "../src/zobrist.h"

void runSearchTests(void) {
    initZobrist(); // must run once before any zobristHash()/search call -- see zobrist.h

    // A material-winning capture is preferred over a quiet move that gains nothing:
    // proves performSearch is actually ranking moves, not just returning
    // generateLegalMoves()'s first result (the old stub's behavior).
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&board, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 3, 6}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    board.moveOwed = true;
    board.turnOwed = false; // isolate to piece moves only, no layer-turn noise

    Move legalMoves[MAX_LEGAL_MOVES];
    int legalCount = generateLegalMoves(&board, legalMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT(legalCount > 1, "the queen has more than one legal move to choose from");

    TEST_ASSERT(strcmp(legalMoves[0].notation, "Fd4g4") != 0,
        "sanity check on the test setup: the capture isn't coincidentally movegen's first result");

    SearchResult result = performSearch(&board, 1);
    TEST_ASSERT(result.bestMove.kind == MOVE_KIND_PIECE, "performSearch returns a piece move here");
    TEST_ASSERT_EQ_STR(result.bestMove.notation, "Fd4g4",
        "performSearch prefers the material-winning capture over generateLegalMoves()'s first (quiet) result");
    TEST_ASSERT(result.nodesSearched > 1, "search actually visits more than a single node");

    // A position with exactly one legal move must return that move.
    CubeBoard forcedBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&forcedBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&forcedBoard, (Square){FACE_F, 1, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    // (two same-color kings is an impossible real position, but performSearch doesn't
    // validate that -- this just needs a shape with a small, known legal-move set)
    forcedBoard.moveOwed = true;
    forcedBoard.turnOwed = false;
    Move forcedLegal[MAX_LEGAL_MOVES];
    int forcedCount = generateLegalMoves(&forcedBoard, forcedLegal, MAX_LEGAL_MOVES);
    TEST_ASSERT(forcedCount > 0, "the forced position has at least one legal move");
    SearchResult forcedResult = performSearch(&forcedBoard, 2);
    bool forcedMoveIsLegal = false;
    for (int i = 0; i < forcedCount; i++) {
        if (strcmp(forcedResult.bestMove.notation, forcedLegal[i].notation) == 0) forcedMoveIsLegal = true;
    }
    TEST_ASSERT(forcedMoveIsLegal, "performSearch's bestMove is always one of the actually-legal moves");

    // Deeper search visits more nodes -- proves depth actually drives real recursion,
    // not the old stub's fixed nodesSearched of 0 or 1.
    SearchResult shallow = performSearch(&board, 1);
    SearchResult deeper = performSearch(&board, 2);
    TEST_ASSERT(deeper.nodesSearched > shallow.nodesSearched, "a deeper search visits more nodes than a shallower one");

    // Regression: two consecutive performSearch calls across a real half-turn
    // boundary, mirroring exactly how useEngineOpponent.ts drives the bot (one
    // analyze() call per half-action). The transposition table persists across
    // performSearch calls (it's a module-level static array, not reset per call); a
    // TT cutoff allowed to fire at the ROOT of the second call could return before
    // ever generating a move list, because the resulting position was already
    // visited -- and cached -- as a child node of the first call's own search tree.
    // That looks exactly like "the engine forgot to play its second half-action."
    CubeBoard turnBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&turnBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    turnBoard.moveOwed = true;
    turnBoard.turnOwed = true; // fresh turn: both piece moves and layer turns are candidates

    SearchResult firstHalf = performSearch(&turnBoard, 3);
    TEST_ASSERT(firstHalf.bestMove.notation[0] != '\0', "the first half-action search returns a real move");

    CubeBoard afterFirstHalf = turnBoard;
    applyMoveToBoard(&afterFirstHalf, &firstHalf.bestMove);
    TEST_ASSERT(afterFirstHalf.moveOwed != afterFirstHalf.turnOwed,
        "exactly one half remains owed after the first half-action completes");

    SearchResult secondHalf = performSearch(&afterFirstHalf, 3);
    TEST_ASSERT(secondHalf.bestMove.notation[0] != '\0',
        "regression: the second half-action's search must not come back empty just "
        "because the position was already visited (and cached) inside the first "
        "search's own tree");

    Move secondHalfLegal[MAX_LEGAL_MOVES];
    int secondHalfLegalCount = generateLegalMoves(&afterFirstHalf, secondHalfLegal, MAX_LEGAL_MOVES);
    bool secondHalfMoveIsLegal = false;
    for (int i = 0; i < secondHalfLegalCount; i++) {
        if (strcmp(secondHalf.bestMove.notation, secondHalfLegal[i].notation) == 0) secondHalfMoveIsLegal = true;
    }
    TEST_ASSERT(secondHalfMoveIsLegal, "the second half-action's bestMove is one of its actually-legal moves");

    // Deterministic version of the same regression, independent of whether a prior
    // search happened to store the child position as NODE_EXACT (it doesn't always --
    // a root's wide alpha-beta window only trips the cutoff for an EXACT entry, not
    // LOWER/UPPER, so the scenario above isn't guaranteed to reproduce it every run).
    // Pre-populate the TT directly with a NODE_EXACT entry for a position, then call
    // performSearch with that exact position at the ROOT -- it must still return a
    // real move, not the cached eval with an empty bestMove.
    CubeBoard cachedBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&cachedBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    cachedBoard.moveOwed = false;
    cachedBoard.turnOwed = true; // only turn moves are legal here

    TTEntry fakeEntry;
    fakeEntry.zobristKey = zobristHash(&cachedBoard);
    fakeEntry.depth = 5; // >= whatever depth performSearch below probes at
    fakeEntry.eval = 42;
    fakeEntry.nodeType = NODE_EXACT;
    fakeEntry.bestMove.kind = MOVE_KIND_LAYER_TURN;
    strcpy(fakeEntry.bestMove.notation, "U");
    storeTranspositionEntry(&fakeEntry);

    SearchResult cachedResult = performSearch(&cachedBoard, 3);
    TEST_ASSERT(cachedResult.bestMove.notation[0] != '\0',
        "regression: a pre-cached NODE_EXACT transposition-table entry for the ROOT "
        "position must not prevent performSearch from returning a real move");
}
