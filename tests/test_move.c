#include <stdbool.h>

#include "test_framework.h"
#include "../src/board.h"
#include "../src/move.h"

void runMoveTests(void) {
    char notation[16];
    moveEncodePieceMove((Square){FACE_F, 1, 4}, (Square){FACE_F, 3, 4}, notation);
    TEST_ASSERT_EQ_STR(notation, "Fe2e4", "encodes a face-prefixed from/to pair");

    Square from, to;
    bool ok = moveDecodePieceMove("Fe2e4", &from, &to);
    TEST_ASSERT(ok, "decodes a valid piece-move notation");
    TEST_ASSERT(from.face == FACE_F && from.row == 1 && from.col == 4, "decoded from-square");
    TEST_ASSERT(to.face == FACE_F && to.row == 3 && to.col == 4, "decoded to-square");

    TEST_ASSERT(!moveDecodePieceMove("U", &from, &to), "turn notation is not a valid piece-move notation");
    TEST_ASSERT(!moveDecodePieceMove("", &from, &to), "empty string is not a valid piece-move notation");

    char squareToken[4];
    moveEncodeSquare((Square){FACE_F, 2, 4}, squareToken);
    TEST_ASSERT_EQ_STR(squareToken, "Fe3", "encodes a lone square");
    Square decoded;
    TEST_ASSERT(moveDecodeSquare("Fe3", &decoded), "decodes a valid square token");
    TEST_ASSERT(decoded.face == FACE_F && decoded.row == 2 && decoded.col == 4, "decoded square");
    TEST_ASSERT(!moveDecodeSquare("Fe33", &decoded), "rejects a square token of the wrong length");

    // applyMoveToBoard's turn-bookkeeping: moveOwed/turnOwed track which half of the
    // turn is left, and sideToMove only flips once both halves are done.
    CubeBoard board = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^7/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    TEST_ASSERT(board.moveOwed && board.turnOwed && board.sideToMove == COLOR_WHITE,
        "a freshly parsed board owes both halves, white to move");

    Move pieceMove = {MOVE_KIND_PIECE, "Fa2a3"};
    applyMoveToBoard(&board, &pieceMove);
    TEST_ASSERT(!board.moveOwed && board.turnOwed, "after a piece move, only the turn half remains owed");
    TEST_ASSERT(board.sideToMove == COLOR_WHITE, "sideToMove has not flipped yet -- only one half is done");
    TEST_ASSERT(!boardGetSquare(&board, (Square){FACE_F, 1, 0}).occupied, "the pawn left its origin square");
    TEST_ASSERT(boardGetSquare(&board, (Square){FACE_F, 2, 0}).occupied, "the pawn arrived at its destination");

    Move turnMove = {MOVE_KIND_LAYER_TURN, "U"};
    applyMoveToBoard(&board, &turnMove);
    TEST_ASSERT(board.moveOwed && board.turnOwed, "once both halves are done, the next player owes both again");
    TEST_ASSERT(board.sideToMove == COLOR_BLACK, "sideToMove flips only once both halves of the turn are complete");

    // Promotion: a pawn move landing on its face's far edge (relative to facing)
    // auto-promotes to queen.
    CubeBoard promoBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&promoBoard, (Square){FACE_F, 6, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move promoMove = {MOVE_KIND_PIECE, "Fe7e8"};
    applyMoveToBoard(&promoBoard, &promoMove);
    BoardSquare promoted = boardGetSquare(&promoBoard, (Square){FACE_F, 7, 4});
    TEST_ASSERT(promoted.occupied && promoted.type == PIECE_QUEEN && promoted.color == COLOR_WHITE,
        "a pawn reaching its face's far edge auto-promotes to a queen");

    // Double-step sets the en-passant target to the skipped square.
    CubeBoard epBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&epBoard, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move doubleStep = {MOVE_KIND_PIECE, "Fe2e4"};
    applyMoveToBoard(&epBoard, &doubleStep);
    TEST_ASSERT(epBoard.hasEnPassantTarget, "a double-step sets an en-passant target");
    TEST_ASSERT(epBoard.enPassantTarget.face == FACE_F && epBoard.enPassantTarget.row == 2
        && epBoard.enPassantTarget.col == 4, "the en-passant target is the skipped-over square");

    // The immediate en-passant capture reply removes the captured pawn (which sits
    // beside the mover's destination, not on it) and clears the target afterward.
    // Black's pawn (facing -row) double-steps from row 6 to row 4, skipping row 5;
    // white's adjacent pawn captures diagonally onto that empty row-5 square.
    CubeBoard captureBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&captureBoard, (Square){FACE_F, 4, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&captureBoard, (Square){FACE_F, 4, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_ROW});
    captureBoard.hasEnPassantTarget = true;
    captureBoard.enPassantTarget = (Square){FACE_F, 5, 3};
    Move enPassantCapture = {MOVE_KIND_PIECE, "Fe5d6"};
    applyMoveToBoard(&captureBoard, &enPassantCapture);
    TEST_ASSERT(!boardGetSquare(&captureBoard, (Square){FACE_F, 4, 3}).occupied,
        "the captured pawn is removed even though it wasn't on the destination square");
    BoardSquare epMover = boardGetSquare(&captureBoard, (Square){FACE_F, 5, 3});
    TEST_ASSERT(epMover.occupied && epMover.type == PIECE_PAWN && epMover.color == COLOR_WHITE,
        "the capturing pawn lands on the en-passant target square");
    TEST_ASSERT(!captureBoard.hasEnPassantTarget, "the en-passant target is cleared after the capturing reply");

    // Castling relocates the rook too, and any king/rook move (or layer turn scattering
    // either) revokes the corresponding rights.
    CubeBoard castleBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&castleBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&castleBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move castleMove = {MOVE_KIND_PIECE, "Fe1g1"};
    applyMoveToBoard(&castleBoard, &castleMove);
    BoardSquare castledKing = boardGetSquare(&castleBoard, (Square){FACE_F, 0, 6});
    BoardSquare castledRook = boardGetSquare(&castleBoard, (Square){FACE_F, 0, 5});
    TEST_ASSERT(castledKing.occupied && castledKing.type == PIECE_KING, "castling moves the king two squares");
    TEST_ASSERT(castledRook.occupied && castledRook.type == PIECE_ROOK, "castling also relocates the rook next to the king");
    TEST_ASSERT(!castleBoard.castling.whiteKingside && !castleBoard.castling.whiteQueenside,
        "castling revokes both of the mover's rights, having moved the king off its home square");

    CubeBoard rookMoveBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move rookMove = {MOVE_KIND_PIECE, "Fh1h4"};
    applyMoveToBoard(&rookMoveBoard, &rookMove);
    TEST_ASSERT(!rookMoveBoard.castling.whiteKingside, "moving the kingside rook off its home square revokes that right");
    TEST_ASSERT(rookMoveBoard.castling.whiteQueenside, "the queenside right survives, untouched by the kingside rook's move");

    CubeBoard rookCaptureBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 4, 7}, (BoardSquare){true, PIECE_QUEEN, COLOR_BLACK, FACING_POS_ROW});
    Move rookCapture = {MOVE_KIND_PIECE, "Fh5h1"}; // black queen captures the kingside rook
    applyMoveToBoard(&rookCaptureBoard, &rookCapture);
    BoardSquare capturedSquare = boardGetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 7});
    TEST_ASSERT(capturedSquare.occupied && capturedSquare.color == COLOR_BLACK,
        "the black queen captured the white rook");
    TEST_ASSERT(!rookCaptureBoard.castling.whiteKingside,
        "losing the kingside rook to capture revokes the kingside right");
    TEST_ASSERT(rookCaptureBoard.castling.whiteQueenside,
        "the queenside right is unaffected by a capture on the other side");

    CubeBoard turnScatterBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 4}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move faceTurn = {MOVE_KIND_LAYER_TURN, "F"};
    applyMoveToBoard(&turnScatterBoard, &faceTurn);
    TEST_ASSERT(!turnScatterBoard.castling.whiteKingside && !turnScatterBoard.castling.whiteQueenside,
        "a layer turn that rotates the king/rooks off their home squares revokes rights too, not just piece moves");
}
