#include <stdbool.h>
#include <string.h>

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

    // Regression: packed fromIdx/toIdx must round-trip EVERY square, not just face F.
    // They were uint8_t while SQUARE_INDEX spans 0..383, so squares on faces L (256..)
    // and R (320..) truncated onto U/D -- every piece move generated/decoded on those
    // faces was the wrong square. Exhaustively check all six faces.
    for (int face = 0; face < BOARD_FACE_COUNT; face++) {
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                Move packed;
                Square sq = {(Face)face, row, col};
                moveMakePiece(&packed, sq, sq, MOVE_NO_PROMOTION);
                Square back = moveFromSquare(&packed);
                TEST_ASSERT((int)back.face == face && back.row == row && back.col == col,
                    "packed piece move round-trips its square on every face (incl. L/R)");
            }
        }
    }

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

    Move pieceMove;
    TEST_ASSERT(moveFromNotation("Fa2a3", &pieceMove), "test setup decodes");
    applyMoveToBoard(&board, &pieceMove);
    TEST_ASSERT(!board.moveOwed && board.turnOwed, "after a piece move, only the turn half remains owed");
    TEST_ASSERT(board.sideToMove == COLOR_WHITE, "sideToMove has not flipped yet -- only one half is done");
    TEST_ASSERT(!boardGetSquare(&board, (Square){FACE_F, 1, 0}).occupied, "the pawn left its origin square");
    TEST_ASSERT(boardGetSquare(&board, (Square){FACE_F, 2, 0}).occupied, "the pawn arrived at its destination");

    Move turnMove;
    TEST_ASSERT(moveFromNotation("U", &turnMove), "test setup decodes turn");
    applyMoveToBoard(&board, &turnMove);
    TEST_ASSERT(board.moveOwed && board.turnOwed, "once both halves are done, the next player owes both again");
    TEST_ASSERT(board.sideToMove == COLOR_BLACK, "sideToMove flips only once both halves of the turn are complete");

    // Promotion: a pawn move landing on its face's far edge (relative to facing)
    // auto-promotes to queen.
    CubeBoard promoBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&promoBoard, (Square){FACE_F, 6, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move promoMove;
    TEST_ASSERT(moveFromNotation("Fe7e8", &promoMove), "test setup decodes"); // no suffix -> MOVE_NO_PROMOTION -> auto-queen
    applyMoveToBoard(&promoBoard, &promoMove);
    BoardSquare promoted = boardGetSquare(&promoBoard, (Square){FACE_F, 7, 4});
    TEST_ASSERT(promoted.occupied && promoted.type == PIECE_QUEEN && promoted.color == COLOR_WHITE,
        "a pawn reaching its face's far edge auto-promotes to a queen");

    // Under-promotion: the 6-char notation suffix selects the promoted piece type --
    // both when decoded explicitly and when applied via applyMoveToBoard.
    Square upFrom, upTo;
    PieceType promoType;
    TEST_ASSERT(moveDecodePieceMoveFull("Fe7e8n", &upFrom, &upTo, &promoType),
        "6-char promotion notation decodes");
    TEST_ASSERT(upFrom.face == FACE_F && upFrom.row == 6 && upFrom.col == 4
        && upTo.row == 7 && upTo.col == 4 && promoType == PIECE_KNIGHT,
        "the suffix picks the promoted piece (n here)");
    TEST_ASSERT(moveDecodePieceMoveFull("Fe7e8", &upFrom, &upTo, &promoType)
        && promoType == PIECE_QUEEN,
        "a 5-char promotion move still decodes as queen");
    TEST_ASSERT(!moveDecodePieceMoveFull("Fe7e8x", &upFrom, &upTo, &promoType),
        "an unknown promotion suffix is rejected");

    CubeBoard underBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&underBoard, (Square){FACE_F, 6, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move knightPromo;
    TEST_ASSERT(moveFromNotation("Fe7e8n", &knightPromo), "test setup decodes");
    applyMoveToBoard(&underBoard, &knightPromo);
    BoardSquare promotedKnight = boardGetSquare(&underBoard, (Square){FACE_F, 7, 4});
    TEST_ASSERT(promotedKnight.occupied && promotedKnight.type == PIECE_KNIGHT,
        "applyMoveToBoard honors an under-promotion to knight");

    // A Move whose promotion field holds an out-of-range value still queens --
    // defensive fallback for moves built without a real choice.
    CubeBoard fallbackBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&fallbackBoard, (Square){FACE_F, 6, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move legacyMove;
    moveMakePiece(&legacyMove, (Square){FACE_F, 6, 4}, (Square){FACE_F, 7, 4}, 99);
    applyMoveToBoard(&fallbackBoard, &legacyMove);
    BoardSquare fallbackPromoted = boardGetSquare(&fallbackBoard, (Square){FACE_F, 7, 4});
    TEST_ASSERT(fallbackPromoted.occupied && fallbackPromoted.type == PIECE_QUEEN,
        "an out-of-range promotion field falls back to auto-queen");

    // Double-step sets the en-passant target to the skipped square.
    CubeBoard epBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&epBoard, (Square){FACE_F, 1, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_ROW});
    Move doubleStep;
    TEST_ASSERT(moveFromNotation("Fe2e4", &doubleStep), "test setup decodes");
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
    boardSetEnPassantTarget(&captureBoard, true, (Square){FACE_F, 5, 3});
    Move enPassantCapture;
    TEST_ASSERT(moveFromNotation("Fe5d6", &enPassantCapture), "test setup decodes");
    applyMoveToBoard(&captureBoard, &enPassantCapture);
    TEST_ASSERT(!boardGetSquare(&captureBoard, (Square){FACE_F, 4, 3}).occupied,
        "the captured pawn is removed even though it wasn't on the destination square");
    BoardSquare epMover = boardGetSquare(&captureBoard, (Square){FACE_F, 5, 3});
    TEST_ASSERT(epMover.occupied && epMover.type == PIECE_PAWN && epMover.color == COLOR_WHITE,
        "the capturing pawn lands on the en-passant target square");
    TEST_ASSERT(!captureBoard.hasEnPassantTarget, "the en-passant target is cleared after the capturing reply");

    // A pawn facing -row also sets a target when it double-steps (row 6 -> row 4).
    CubeBoard negRowBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 b");
    boardSetSquare(&negRowBoard, (Square){FACE_F, 6, 3}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_ROW});
    Move negRowDoubleStep;
    TEST_ASSERT(moveFromNotation("Fd7d5", &negRowDoubleStep), "test setup decodes");
    applyMoveToBoard(&negRowBoard, &negRowDoubleStep);
    TEST_ASSERT(negRowBoard.hasEnPassantTarget, "a -row double-step sets an en-passant target");
    TEST_ASSERT(negRowBoard.enPassantTarget.face == FACE_F && negRowBoard.enPassantTarget.row == 5
        && negRowBoard.enPassantTarget.col == 3, "the -row en-passant target is the skipped-over square");

    // Pawns that move along columns: black (facing -col) double-steps from col 6 to
    // col 4 on row 4, so the target is (4, 5). White (facing +col) on (3, 4) captures
    // diagonally onto it. The victim is on (4, 4), and the white rook on (3, 5) -- the
    // square the old row-only rule cleared -- must stay.
    CubeBoard colBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&colBoard, (Square){FACE_F, 3, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_COL});
    boardSetSquare(&colBoard, (Square){FACE_F, 4, 4}, (BoardSquare){true, PIECE_PAWN, COLOR_BLACK, FACING_NEG_COL});
    boardSetSquare(&colBoard, (Square){FACE_F, 3, 5}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, 0});
    boardSetEnPassantTarget(&colBoard, true, (Square){FACE_F, 4, 5});
    Move colCapture;
    TEST_ASSERT(moveFromNotation("Fe4f5", &colCapture), "test setup decodes");
    applyMoveToBoard(&colBoard, &colCapture);
    TEST_ASSERT(!boardGetSquare(&colBoard, (Square){FACE_F, 4, 4}).occupied,
        "a column-facing en-passant capture removes the pawn that double-stepped");
    BoardSquare colRook = boardGetSquare(&colBoard, (Square){FACE_F, 3, 5});
    TEST_ASSERT(colRook.occupied && colRook.type == PIECE_ROOK && colRook.color == COLOR_WHITE,
        "a column-facing en-passant capture leaves the square beside the mover alone");
    BoardSquare colMover = boardGetSquare(&colBoard, (Square){FACE_F, 4, 5});
    TEST_ASSERT(colMover.occupied && colMover.type == PIECE_PAWN && colMover.color == COLOR_WHITE,
        "the column-facing capturer lands on the en-passant target square");

    // A column-facing push changes the column but is not a capture: nothing else moves.
    CubeBoard colPushBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w");
    boardSetSquare(&colPushBoard, (Square){FACE_F, 3, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_POS_COL});
    Move colPush;
    TEST_ASSERT(moveFromNotation("Fb4d4", &colPush), "test setup decodes");
    applyMoveToBoard(&colPushBoard, &colPush);
    TEST_ASSERT(colPushBoard.hasEnPassantTarget && colPushBoard.enPassantTarget.row == 3
        && colPushBoard.enPassantTarget.col == 2, "a column-facing double-step sets the skipped square as target");
    TEST_ASSERT(colPushBoard.hasEnPassantFacing && colPushBoard.enPassantFacing == FACING_POS_COL,
        "a double-step records the facing of the pawn that moved");
    boardRefreshPosition(&colPushBoard);
    size_t colPushLen = strlen(colPushBoard.position);
    TEST_ASSERT(colPushLen > 4 && strcmp(colPushBoard.position + colPushLen - 4, "Fc4>") == 0,
        "the position string carries the en-passant facing marker");

    // Two black pawns could each have double-stepped through Fc3: one on (3, 2) facing
    // +row, one on (2, 3) facing +col, both with empty origins. The marker says the
    // +col pawn moved, so White's capture Fb4c3 removes (2, 3) and keeps (3, 2).
    const char *ambiguousBlocks =
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/2p^5/3p>4/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w - ";
    char ambiguousWithMarker[1024];
    snprintf(ambiguousWithMarker, sizeof(ambiguousWithMarker), "%sFc3>", ambiguousBlocks);
    CubeBoard ambiguous = boardFromPosition(ambiguousWithMarker);
    boardSetSquare(&ambiguous, (Square){FACE_F, 3, 1}, (BoardSquare){true, PIECE_PAWN, COLOR_WHITE, FACING_NEG_ROW});
    Move ambiguousCapture;
    TEST_ASSERT(moveFromNotation("Fb4c3", &ambiguousCapture), "test setup decodes");
    applyMoveToBoard(&ambiguous, &ambiguousCapture);
    TEST_ASSERT(!boardGetSquare(&ambiguous, (Square){FACE_F, 2, 3}).occupied,
        "the en-passant facing marker picks the pawn that double-stepped");
    TEST_ASSERT(boardGetSquare(&ambiguous, (Square){FACE_F, 3, 2}).occupied,
        "the other candidate pawn stays on the board");

    // Castling relocates the rook too, and any king/rook move (or layer turn scattering
    // either) revokes the corresponding rights.
    CubeBoard castleBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&castleBoard, (Square){FACE_F, 0, 3}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&castleBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move castleMove;
    TEST_ASSERT(moveFromNotation("Fd1f1", &castleMove), "test setup decodes");
    applyMoveToBoard(&castleBoard, &castleMove);
    BoardSquare castledKing = boardGetSquare(&castleBoard, (Square){FACE_F, 0, 5});
    BoardSquare castledRook = boardGetSquare(&castleBoard, (Square){FACE_F, 0, 4});
    TEST_ASSERT(castledKing.occupied && castledKing.type == PIECE_KING, "castling moves the king two squares");
    TEST_ASSERT(castledRook.occupied && castledRook.type == PIECE_ROOK, "castling also relocates the rook next to the king");
    TEST_ASSERT(!castleBoard.castling.whiteKingside && !castleBoard.castling.whiteQueenside,
        "castling revokes both of the mover's rights, having moved the king off its home square");

    CubeBoard rookMoveBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 3}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookMoveBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move rookMove;
    TEST_ASSERT(moveFromNotation("Fh1h4", &rookMove), "test setup decodes");
    applyMoveToBoard(&rookMoveBoard, &rookMove);
    TEST_ASSERT(!rookMoveBoard.castling.whiteKingside, "moving the kingside rook off its home square revokes that right");
    TEST_ASSERT(rookMoveBoard.castling.whiteQueenside, "the queenside right survives, untouched by the kingside rook's move");

    CubeBoard rookCaptureBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 3}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&rookCaptureBoard, (Square){FACE_F, 4, 7}, (BoardSquare){true, PIECE_QUEEN, COLOR_BLACK, FACING_POS_ROW});
    Move rookCapture;
    TEST_ASSERT(moveFromNotation("Fh5h1", &rookCapture), "test setup decodes"); // black queen captures the kingside rook
    applyMoveToBoard(&rookCaptureBoard, &rookCapture);
    BoardSquare capturedSquare = boardGetSquare(&rookCaptureBoard, (Square){FACE_F, 0, 7});
    TEST_ASSERT(capturedSquare.occupied && capturedSquare.color == COLOR_BLACK,
        "the black queen captured the white rook");
    TEST_ASSERT(!rookCaptureBoard.castling.whiteKingside,
        "losing the kingside rook to capture revokes the kingside right");
    TEST_ASSERT(rookCaptureBoard.castling.whiteQueenside,
        "the queenside right is unaffected by a capture on the other side");

    // A layer turn that scatters the king/rooks must NOT revoke castling -- only a real
    // king/rook piece move does. The moved flag travelling with the piece is what makes
    // that distinction; rights themselves are untouched by a turn.
    CubeBoard turnScatterBoard = boardFromPosition(
        "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w KQ -");
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 3}, (BoardSquare){true, PIECE_KING, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 7}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    boardSetSquare(&turnScatterBoard, (Square){FACE_F, 0, 0}, (BoardSquare){true, PIECE_ROOK, COLOR_WHITE, FACING_POS_ROW});
    Move faceTurn;
    TEST_ASSERT(moveFromNotation("F", &faceTurn), "test setup decodes turn");
    applyMoveToBoard(&turnScatterBoard, &faceTurn);
    TEST_ASSERT(turnScatterBoard.castling.whiteKingside && turnScatterBoard.castling.whiteQueenside,
        "a layer turn that scatters the king/rooks leaves castling rights intact");
    BoardSquare scatteredKing = boardGetSquare(&turnScatterBoard, turnScatterBoard.kingSquare[COLOR_WHITE]);
    TEST_ASSERT(scatteredKing.type == PIECE_KING && !squareMoved(scatteredKing),
        "the king is scattered but not marked moved by the turn");

    // ...and only now, when that scattered king actually makes a piece move, do the
    // rights fall.
    Square scatteredKingSquare = turnScatterBoard.kingSquare[COLOR_WHITE];
    Square kingStep = {scatteredKingSquare.face, scatteredKingSquare.row + 1, scatteredKingSquare.col};
    Move kingMove;
    moveMakePiece(&kingMove, scatteredKingSquare, kingStep, MOVE_NO_PROMOTION);
    applyMoveToBoard(&turnScatterBoard, &kingMove);
    TEST_ASSERT(!turnScatterBoard.castling.whiteKingside && !turnScatterBoard.castling.whiteQueenside,
        "a real king piece move after the turn revokes both of that color's rights");
}

