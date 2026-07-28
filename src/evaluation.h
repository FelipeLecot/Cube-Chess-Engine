#ifndef EVALUATION_H
#define EVALUATION_H

#include "board.h"

/* TODO(rules-engine): always 0. Real evaluation (material + per-face piece-square
 * tables) needs the real board representation first. */
int evaluatePosition(const CubeBoard *board);

#endif
