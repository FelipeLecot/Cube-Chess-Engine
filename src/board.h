#ifndef BOARD_H
#define BOARD_H

/* TODO(rules-engine): a real cube board needs 6 faces of 8x8 squares, adjacency between
 * face edges (so pieces/attacks can cross faces), and per-face piece "facing direction"
 * (pawns reorient when the face they're on gets turned by a layer move). None of that
 * is modeled yet. This stub only carries an opaque position string through the HTTP
 * contract (see docs/engine-contract.md) so both sides of the stub can be wired up. */

typedef struct {
    char position[256];
} CubeBoard;

CubeBoard boardFromPosition(const char *position);

#endif
