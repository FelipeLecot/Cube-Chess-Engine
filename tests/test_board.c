#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "test_framework.h"
#include "../src/board.h"

static CubeBoard emptyBoardWhiteToMove(void) {
    return boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
}

void runBoardTests(void) {
    CubeBoard empty = emptyBoardWhiteToMove();
    TEST_ASSERT_EQ_STR(empty.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - -",
        "empty board round-trips to the same canonical string, defaulting to no castling rights / no en-passant target");
    TEST_ASSERT(empty.sideToMove == COLOR_WHITE, "empty board side to move is white");
    TEST_ASSERT(!boardGetSquare(&empty, (Square){FACE_U, 0, 0}).occupied, "U a1 is empty");
    TEST_ASSERT(!empty.castling.whiteKingside && !empty.castling.whiteQueenside
        && !empty.castling.blackKingside && !empty.castling.blackQueenside,
        "no trailing tokens means no castling rights");
    TEST_ASSERT(!empty.hasEnPassantTarget, "no trailing tokens means no en-passant target");
    TEST_ASSERT(empty.moveOwed && empty.turnOwed, "a freshly parsed board owes both halves of the turn");

    const char *withPieces =
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBQKBNR:"
        "rnbkqbnr/p^p^p^p^p^p^p^p^/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b";
    CubeBoard board = boardFromPosition(withPieces);
    TEST_ASSERT(board.sideToMove == COLOR_BLACK, "side to move parses as black");

    BoardSquare whiteKing = boardGetSquare(&board, (Square){FACE_F, 0, 4});
    TEST_ASSERT(whiteKing.occupied && whiteKing.type == PIECE_KING && whiteKing.color == COLOR_WHITE,
        "white king parsed on F e1");

    BoardSquare whitePawn = boardGetSquare(&board, (Square){FACE_F, 1, 0});
    TEST_ASSERT(whitePawn.occupied && whitePawn.type == PIECE_PAWN && whitePawn.color == COLOR_WHITE
        && whitePawn.facing == FACING_POS_ROW, "white pawn on F a2 faces +row");

    BoardSquare blackPawn = boardGetSquare(&board, (Square){FACE_B, 6, 0});
    TEST_ASSERT(blackPawn.occupied && blackPawn.type == PIECE_PAWN && blackPawn.color == COLOR_BLACK
        && blackPawn.facing == FACING_POS_ROW, "black pawn on B a7 faces +row");

    char withPiecesCanonical[300];
    snprintf(withPiecesCanonical, sizeof(withPiecesCanonical), "%s - -", withPieces);
    TEST_ASSERT_EQ_STR(board.position, withPiecesCanonical, "populated board round-trips to the same canonical string");

    TEST_ASSERT(faceToChar(FACE_R) == 'R', "faceToChar R");
    TEST_ASSERT(faceFromChar('L') == FACE_L, "faceFromChar L");

    CubeBoard mutable = emptyBoardWhiteToMove();
    boardSetSquare(&mutable, (Square){FACE_F, 2, 2}, (BoardSquare){true, PIECE_QUEEN, COLOR_WHITE, FACING_POS_ROW});
    TEST_ASSERT(boardGetSquare(&mutable, (Square){FACE_F, 2, 2}).occupied, "boardSetSquare places a piece");
    boardClearSquare(&mutable, (Square){FACE_F, 2, 2});
    TEST_ASSERT(!boardGetSquare(&mutable, (Square){FACE_F, 2, 2}).occupied, "boardClearSquare removes it");
    boardRefreshPosition(&mutable);
    TEST_ASSERT_EQ_STR(mutable.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - -",
        "boardRefreshPosition re-derives the canonical string after direct mutation");

    // Castling rights: full, partial, and none, all round-trip through the string.
    CubeBoard fullRights = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQkq -");
    TEST_ASSERT(fullRights.castling.whiteKingside && fullRights.castling.whiteQueenside
        && fullRights.castling.blackKingside && fullRights.castling.blackQueenside,
        "KQkq parses as all four rights");
    TEST_ASSERT_EQ_STR(fullRights.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQkq -",
        "full castling rights round-trip");

    CubeBoard partialRights = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b Qk -");
    TEST_ASSERT(!partialRights.castling.whiteKingside && partialRights.castling.whiteQueenside
        && partialRights.castling.blackKingside && !partialRights.castling.blackQueenside,
        "Qk parses as only white-queenside and black-kingside");
    TEST_ASSERT_EQ_STR(partialRights.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b Qk -",
        "partial castling rights round-trip in KQkq order regardless of input order");

    // En-passant target square round-trips.
    CubeBoard withEp = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3");
    TEST_ASSERT(withEp.hasEnPassantTarget, "en-passant target parses as present");
    TEST_ASSERT(withEp.enPassantTarget.face == FACE_F && withEp.enPassantTarget.col == 4
        && withEp.enPassantTarget.row == 2, "en-passant target square decodes to Fe3");
    TEST_ASSERT_EQ_STR(withEp.position,
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3",
        "en-passant target round-trips");
    TEST_ASSERT(!withEp.hasEnPassantFacing, "an en-passant square without a marker has no known facing");

    // The optional facing marker after the en-passant square round-trips.
    CubeBoard withEpFacing = boardFromPosition("8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3v");
    TEST_ASSERT(withEpFacing.hasEnPassantTarget && withEpFacing.hasEnPassantFacing
        && withEpFacing.enPassantFacing == FACING_NEG_ROW, "an en-passant facing marker parses");
    TEST_ASSERT_EQ_STR(withEpFacing.position, "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3v", "an en-passant facing marker round-trips");
    CubeBoard badMarker = boardFromPosition("8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - Fe3x");
    TEST_ASSERT(!badMarker.hasEnPassantTarget, "an unknown en-passant marker is rejected with the token");

    // Missing trailing tokens (position strings written before this phase existed)
    // still parse without breaking -- default to "- -", not "KQkq -".
    CubeBoard legacyFormat = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b");
    TEST_ASSERT(!legacyFormat.castling.whiteKingside && !legacyFormat.castling.whiteQueenside
        && !legacyFormat.castling.blackKingside && !legacyFormat.castling.blackQueenside,
        "a position string with no trailing tokens defaults to no castling rights");
    TEST_ASSERT(!legacyFormat.hasEnPassantTarget,
        "a position string with no trailing tokens defaults to no en-passant target");
    TEST_ASSERT(legacyFormat.sideToMove == COLOR_BLACK, "side to move still parses correctly with no trailing tokens");
}
