#include "board.h"

#include <string.h>

CubeBoard boardFromPosition(const char *position) {
    CubeBoard board;
    strncpy(board.position, position, sizeof(board.position) - 1);
    board.position[sizeof(board.position) - 1] = '\0';
    return board;
}
