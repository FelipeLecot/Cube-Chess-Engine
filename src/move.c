#include "move.h"

#include <stdio.h>
#include <string.h>

void moveEncodePieceMove(Square from, Square to, char outNotation[16]) {
    snprintf(outNotation, 16, "%c%c%c%c%c",
        faceToChar(from.face),
        (char)('a' + from.col), (char)('1' + from.row),
        (char)('a' + to.col), (char)('1' + to.row));
}

bool moveDecodePieceMove(const char *notation, Square *outFrom, Square *outTo) {
    if (notation == NULL || strlen(notation) != 5) return false;

    int fromCol = notation[1] - 'a';
    int fromRow = notation[2] - '1';
    int toCol = notation[3] - 'a';
    int toRow = notation[4] - '1';
    if (fromCol < 0 || fromCol > 7 || fromRow < 0 || fromRow > 7) return false;
    if (toCol < 0 || toCol > 7 || toRow < 0 || toRow > 7) return false;

    Face face = faceFromChar(notation[0]);
    outFrom->face = face;
    outFrom->row = fromRow;
    outFrom->col = fromCol;
    outTo->face = face;
    outTo->row = toRow;
    outTo->col = toCol;
    return true;
}
