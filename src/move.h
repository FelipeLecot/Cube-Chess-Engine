#ifndef MOVE_H
#define MOVE_H

/* TODO(rules-engine): this is a placeholder shape only. Real cube-chess needs two
 * genuinely different move kinds: a piece move (from/to squares, each identified by
 * face+row+col rather than a single 0-63 index) and a layer turn (Rubik's-cube-style
 * notation like "Rw", "R", "L", "M" that can move/reorient many pieces across faces at
 * once). Neither is designed yet — this struct only exists so the HTTP stub responses
 * have something to serialize. */

typedef enum {
    MOVE_KIND_PIECE,
    MOVE_KIND_LAYER_TURN
} MoveKind;

typedef struct {
    MoveKind kind;
    char notation[16];
} Move;

#endif
