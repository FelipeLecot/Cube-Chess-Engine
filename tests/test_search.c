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
    // Both sides need a king now: search.c's hasKing terminal check (capture-the-king
    // rules) treats a kingless side to move as an immediate loss, so a king-less test
    // board would hit that at the ROOT before ever reaching the material-preference
    // logic this test actually exercises. Off the queen's row/column/diagonals
    // entirely (row 3, col 3, row==col, row+col==6) so neither king is itself an
    // (even more tempting) capture target that would outrank the intended Fd4g4.
    boardSetSquare(&board, (Square){FACE_F, 0, 1}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&board, (Square){FACE_F, 1, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    board.moveOwed = true;
    board.turnOwed = false; // isolate to piece moves only, no layer-turn noise

    Move legalMoves[MAX_LEGAL_MOVES];
    int legalCount = generateLegalMoves(&board, legalMoves, MAX_LEGAL_MOVES);
    TEST_ASSERT(legalCount > 1, "the queen has more than one legal move to choose from");

    TEST_ASSERT(!testMoveIs(&legalMoves[0], "Fd4g4"),
        "sanity check on the test setup: the capture isn't coincidentally movegen's first result");

    SearchResult result = performSearch(&board, 1);
    TEST_ASSERT(result.bestMove.kind == MOVE_KIND_PIECE, "performSearch returns a piece move here");
    TEST_ASSERT(testMoveIs(&result.bestMove, "Fd4g4"),
        "performSearch prefers the material-winning capture over movegen's first (quiet) result");
    TEST_ASSERT(result.nodesSearched > 1, "search actually visits more than a single node");

    // A position with exactly one legal move must return that move.
    CubeBoard forcedBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&forcedBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&forcedBoard, (Square){FACE_F, 1, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    // (two same-color kings is an impossible real position, but performSearch doesn't
    // validate that -- this just needs a shape with a small, known legal-move set)
    // Black needs a king too now (search.c's hasKing terminal check), well out of
    // either white king's one-step reach so it isn't an incidental capture target.
    boardSetSquare(&forcedBoard, (Square){FACE_F, 7, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    forcedBoard.moveOwed = true;
    forcedBoard.turnOwed = false;
    Move forcedLegal[MAX_LEGAL_MOVES];
    int forcedCount = generateLegalMoves(&forcedBoard, forcedLegal, MAX_LEGAL_MOVES);
    TEST_ASSERT(forcedCount > 0, "the forced position has at least one legal move");
    SearchResult forcedResult = performSearch(&forcedBoard, 2);
    bool forcedMoveIsLegal = false;
    for (int i = 0; i < forcedCount; i++) {
        if (moveEquals(&forcedResult.bestMove, &forcedLegal[i])) forcedMoveIsLegal = true;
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
    // Both sides need a king (search.c's hasKing terminal check), off the queen's
    // row/column/diagonals so neither is an incidental capture target.
    boardSetSquare(&turnBoard, (Square){FACE_F, 0, 1}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&turnBoard, (Square){FACE_F, 1, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    turnBoard.moveOwed = true;
    turnBoard.turnOwed = true; // fresh turn: both piece moves and layer turns are candidates

    SearchResult firstHalf = performSearch(&turnBoard, 3);
    TEST_ASSERT(firstHalf.bestMove.toIdx != 0 || firstHalf.bestMove.fromIdx != 0 || firstHalf.bestMove.promotion != 0, "the first half-action search returns a real move");

    CubeBoard afterFirstHalf = turnBoard;
    applyMoveToBoard(&afterFirstHalf, &firstHalf.bestMove);
    TEST_ASSERT(afterFirstHalf.moveOwed != afterFirstHalf.turnOwed,
        "exactly one half remains owed after the first half-action completes");

    SearchResult secondHalf = performSearch(&afterFirstHalf, 3);
    TEST_ASSERT(!moveEqualsEmpty(&secondHalf.bestMove),
        "regression: the second half-action's search must not come back empty just "
        "because the position was already visited (and cached) inside the first "
        "search's own tree");

    Move secondHalfLegal[MAX_LEGAL_MOVES];
    int secondHalfLegalCount = generateLegalMoves(&afterFirstHalf, secondHalfLegal, MAX_LEGAL_MOVES);
    bool secondHalfMoveIsLegal = false;
    for (int i = 0; i < secondHalfLegalCount; i++) {
        if (moveEquals(&secondHalf.bestMove, &secondHalfLegal[i])) secondHalfMoveIsLegal = true;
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
    // Both sides need a king (search.c's hasKing terminal check), off the rook's row/
    // column so neither is an incidental capture target.
    boardSetSquare(&cachedBoard, (Square){FACE_F, 0, 1}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&cachedBoard, (Square){FACE_F, 1, 7}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    cachedBoard.moveOwed = false;
    cachedBoard.turnOwed = true; // only turn moves are legal here

    TTEntry fakeEntry;
    fakeEntry.zobristKey = zobristHash(&cachedBoard);
    fakeEntry.depth = 5; // >= whatever depth performSearch below probes at
    fakeEntry.eval = 42;
    fakeEntry.nodeType = NODE_EXACT;
    Move fakeTurn;
    TEST_ASSERT(moveFromNotation("U", &fakeTurn), "test setup decodes turn");
    fakeEntry.bestMove = fakeTurn;
    storeTranspositionEntry(&fakeEntry);

    SearchResult cachedResult = performSearch(&cachedBoard, 3);
    TEST_ASSERT(!moveEqualsEmpty(&cachedResult.bestMove),
        "regression: a pre-cached NODE_EXACT transposition-table entry for the ROOT "
        "position must not prevent performSearch from returning a real move");

    // ---- Game-over detection: king-captured vs draw (capture-the-king rules) ----
    // Under capture-the-king rules (see movegen.h) check never blocks a move, so a
    // boxed-in king can always step onto (or capture into) an attacked square -- a
    // flat-chess-style "checkmate in 1" construction no longer produces zero legal
    // moves at all; it just hands the king a capture. What search now scores as
    // decisive is board.hasKing[sideToMove] going false (see negamax's terminal
    // check), tested at the search ROOT below.
    //
    // King-captured, one ply from now: white's queen is adjacent to black's
    // undefended lone king (moveOwed only, no layer-turn noise) and simply captures
    // it. Pieces are face-confined (see piece_moves.c), so everything lives on one face.
    CubeBoard captureBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&captureBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&captureBoard, (Square){FACE_F, 3, 3}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&captureBoard, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    captureBoard.moveOwed = true;
    captureBoard.turnOwed = false; // second half of an in-progress turn: this move completes it

    Move captureCandidates[MAX_LEGAL_MOVES];
    int captureCandidateCount = generateLegalMoves(&captureBoard, captureCandidates, MAX_LEGAL_MOVES);
    TEST_ASSERT(anyMoveIs(captureCandidates, captureCandidateCount, "Fd4e4"),
        "sanity check: capturing the undefended king is an ordinary legal move now");

    SearchResult captureResult = performSearch(&captureBoard, 1);
    TEST_ASSERT(testMoveIs(&captureResult.bestMove, "Fd4e4"), "search finds and plays the king capture");
    TEST_ASSERT(captureResult.evaluationCentipawns == MATE_SCORE - 1,
        "capturing the king one half-action from now scores MATE_SCORE - 1 (distance 1, "
        "since the loss is only realized once the now-kingless side is asked to move)");

    // Deeper search of the same position must agree exactly: the hasKing terminal
    // check fires unconditionally regardless of remaining depth budget, so the
    // distance-encoded score can't drift with iterative deepening or TT reuse
    // (entries persist across calls/iterations, which would expose any rebasing bug).
    SearchResult deeperCapture = performSearch(&captureBoard, 3);
    TEST_ASSERT(deeperCapture.evaluationCentipawns == MATE_SCORE - 1,
        "deeper search reports the SAME distance to a forced king capture");

    SearchResult repeatCapture = performSearch(&captureBoard, 1);
    TEST_ASSERT(repeatCapture.evaluationCentipawns == captureResult.evaluationCentipawns,
        "repeated search of the same position gives the same score");

    // Already lost, right now: no capturing move needed to demonstrate the terminal
    // check itself -- a side to move with no king at all (never placed on the board)
    // scores exactly -MATE_SCORE (distance 0) and has no move to make.
    CubeBoard noKingBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b");
    boardSetSquare(&noKingBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    noKingBoard.moveOwed = true;
    noKingBoard.turnOwed = false;
    SearchResult noKingResult = performSearch(&noKingBoard, 2);
    TEST_ASSERT(noKingResult.evaluationCentipawns == -MATE_SCORE,
        "a side to move with no king at all, right now, scores exactly -MATE_SCORE (distance 0)");
    TEST_ASSERT(moveEqualsEmpty(&noKingResult.bestMove),
        "a side with no king has no bestMove to play");

    // Truly zero legal moves (the rare draw edge case, no longer a check-related
    // trap): a king plus three pawns packed into a corner, each individually
    // immobile -- same construction as test_movegen.c's stuckBoard. A flat-loss
    // engine would score this -900000-ish; it must be exactly 0.
    CubeBoard stuck = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b");
    boardSetSquare(&stuck, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&stuck, (Square){FACE_F, 0, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_ROW});
    boardSetSquare(&stuck, (Square){FACE_F, 1, 0}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_COL});
    boardSetSquare(&stuck, (Square){FACE_F, 1, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_ROW});
    stuck.moveOwed = true;
    stuck.turnOwed = false;
    TEST_ASSERT(generateLegalMoves(&stuck, legalMoves, MAX_LEGAL_MOVES) == 0,
        "sanity check: the stuck setup really has zero legal moves");
    SearchResult stuckResult = performSearch(&stuck, 2);
    TEST_ASSERT(stuckResult.evaluationCentipawns == 0,
        "genuinely zero legal moves (not a check trap) scores exactly 0 (draw), distinct from a king-captured loss");

    // ---- TT mate-score rebasing arithmetic (unit-level; see search.h) ----
    // A node 3 plies from the root observing "mate in 5 root plies" stores
    // node-relative "mate in 2 from here"; probed later from ply 7, it must read
    // back as "mate in 9 root plies".
    TEST_ASSERT(searchEvalToNodeRelative(MATE_SCORE - 5, 3) == MATE_SCORE - 2,
        "store rebasing converts a root-relative mate score to node-relative");
    TEST_ASSERT(searchEvalFromNodeRelative(MATE_SCORE - 2, 7) == MATE_SCORE - 9,
        "probe rebasing restores the correct root-relative mate distance");
    TEST_ASSERT(searchEvalToNodeRelative(-(MATE_SCORE - 4), 2) == -(MATE_SCORE - 2),
        "store rebasing mirrors for the losing side");
    TEST_ASSERT(searchEvalFromNodeRelative(-(MATE_SCORE - 2), 6) == -(MATE_SCORE - 8),
        "probe rebasing mirrors for the losing side");
    bool rebaseRoundtrip = true;
    int sampleEvals[] = {MATE_SCORE, MATE_SCORE - 4095, -(MATE_SCORE - 4095), -MATE_SCORE};
    int samplePlies[] = {0, 1, 3, 17};
    for (int e = 0; e < 4 && rebaseRoundtrip; e++) {
        for (int p = 0; p < 4 && rebaseRoundtrip; p++) {
            int original = sampleEvals[e];
            int roundtripped = searchEvalFromNodeRelative(
                searchEvalToNodeRelative(original, samplePlies[p]), samplePlies[p]);
            if (roundtripped != original) rebaseRoundtrip = false;
        }
    }
    TEST_ASSERT(rebaseRoundtrip, "rebase helpers round-trip every mate-boundary eval");
    TEST_ASSERT(searchEvalToNodeRelative(42, 9) == 42 && searchEvalFromNodeRelative(-12345, 4) == -12345,
        "ordinary (non-mate-range) evals pass through rebasing untouched");

    // ---- Quiescence: the horizon must not score material that is about to be
    // recaptured. Black (mid-turn, piece moves only) has a rook on f5 attacked by
    // white's e4 pawn; black's one counter-resource is Rxf2 -- where white's rook on
    // f1 recaptures. A plain depth-1 search WITHOUT quiescence picks Rxf2 (its child
    // static eval sees near-equal material, ~-80); WITH quiescence the recapture is
    // resolved (that line drops to ~-600), so black declines the trade: a quiet rook
    // move scores better and bestMove is NOT the capture.
    CubeBoard horizon = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b - -");
    boardSetSquare(&horizon, (Square){FACE_F, 7, 0}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&horizon, (Square){FACE_F, 4, 5}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&horizon, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&horizon, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&horizon, (Square){FACE_F, 1, 5}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&horizon, (Square){FACE_F, 0, 5}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    horizon.sideToMove = COLOR_BLACK;
    horizon.moveOwed = true;
    horizon.turnOwed = false; // mid-turn: black's candidates here are piece moves only

    SearchResult horizonResult = performSearch(&horizon, 1);
    TEST_ASSERT(!testMoveIs(&horizonResult.bestMove, "Ff5f2"),
        "quiescence sees Rxf2 runs into Rxf2, so black declines the trade "
        "(without it, Rxf2's child static eval ~-80 looks like the best try)");
    TEST_ASSERT(horizonResult.evaluationCentipawns <= -150,
        "the declined trade reports black's true standing (~-200), not the "
        "trade-happy ~-80");
    SearchResult deepHorizon = performSearch(&horizon, 3);
    TEST_ASSERT(deepHorizon.evaluationCentipawns <= -150,
        "the quiescence verdict holds at deeper nominal depth too");

    // ---- Under-promotion flows through search intact: a winning promotion CAPTURE
    // (g7xh8 winning a rook, no recapture possible) is chosen with the explicit
    // queen-suffix notation rather than being mangled or dropped.
    CubeBoard promoWin = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&promoWin, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&promoWin, (Square){FACE_F, 6, 6}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&promoWin, (Square){FACE_F, 7, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_BLACK, FACING_POS_ROW});
    boardSetSquare(&promoWin, (Square){FACE_F, 7, 0}, (BoardSquare){true, PIECE_KING, COLOR_BLACK, FACING_POS_ROW});
    promoWin.sideToMove = COLOR_WHITE;
    promoWin.moveOwed = true;
    promoWin.turnOwed = false;

    Move promoCandidates[MAX_LEGAL_MOVES];
    int promoCandidateCount = generateLegalMoves(&promoWin, promoCandidates, MAX_LEGAL_MOVES);
    bool hasPromoCapture = false;
    for (int i = 0; i < promoCandidateCount; i++) {
        if (testMoveIs(&promoCandidates[i], "Fg7h8q")) hasPromoCapture = true;
    }
    TEST_ASSERT(hasPromoCapture,
        "the promotion capture appears in the legal-move list with its q suffix");

    SearchResult promoResult = performSearch(&promoWin, 2);
    TEST_ASSERT(testMoveIs(&promoResult.bestMove, "Fg7h8q"),
        "search plays the promotion capture and reports its full suffixed notation");

    // ---- completedDepth: an unbudgeted search finishes every iteration, so the
    // reported completed depth equals the requested one; a 1ms budget on a wide
    // root lets only the never-abortable first iteration finish, so completedDepth
    // must fall below the requested depth. Puzzle verification keys on exactly this
    // (see apps/api/src/puzzle_verification.rs), so it has to actually move. ----
    SearchResult fullDepthResult = performSearch(&turnBoard, 4);
    TEST_ASSERT(fullDepthResult.completedDepth == 4,
        "an unbudgeted search reports the requested depth as completed");
    SearchResult budgetedResult = performSearchWithTime(&turnBoard, 6, 1);
    TEST_ASSERT(budgetedResult.completedDepth >= 1 && budgetedResult.completedDepth < 6,
        "a time-budgeted search reports the depth it actually completed, below the request");
}


