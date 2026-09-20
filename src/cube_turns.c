#include "cube_turns.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static void rotateVec3(const int v[3], Axis axis, int quarterTurns, int out[3]) {
    int x = v[0], y = v[1], z = v[2];
    int steps = ((quarterTurns % 4) + 4) % 4;
    for (int i = 0; i < steps; i++) {
        if (axis == AXIS_X) {
            int ny = -z, nz = y;
            y = ny; z = nz;
        } else if (axis == AXIS_Y) {
            int nx = z, nz = -x;
            x = nx; z = nz;
        } else {
            int nx = -y, ny = x;
            x = nx; y = ny;
        }
    }
    out[0] = x; out[1] = y; out[2] = z;
}

static int dot3(const int a[3], const int b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

int squareDepth(Square square, Axis axis) {
    // Centered coordinates on a doubled scale: 2*(i - (BOARD_SIZE-1)/2.0) for each
    // in-plane axis, i.e. an integer in -(BOARD_SIZE-1)..+(BOARD_SIZE-1), so a turn is
    // a pure permutation+sign-flip with no floating-point drift (mirrors
    // apps/web/src/game/cubeTurns.ts).
    const FaceAxes *axes = &FACE_AXES[square.face];
    int idx = (int)axis;
    int last = BOARD_SIZE - 1;
    int normal2 = axes->normal[idx] * last;
    int col2 = axes->colAxis[idx] * (2 * square.col - last);
    int row2 = axes->rowAxis[idx] * (2 * square.row - last);
    return (normal2 + col2 + row2 + last) / 2;
}

Square rotateSquare(Square square, Axis axis, int quarterTurns) {
    const FaceAxes *axes = &FACE_AXES[square.face];
    int last = BOARD_SIZE - 1;
    int offset2[3];
    for (int i = 0; i < 3; i++) {
        offset2[i] = axes->colAxis[i] * (2 * square.col - last) + axes->rowAxis[i] * (2 * square.row - last);
    }

    int newNormal[3];
    rotateVec3(axes->normal, axis, quarterTurns, newNormal);
    int newOffset2[3];
    rotateVec3(offset2, axis, quarterTurns, newOffset2);

    Face newFace = faceFromNormal(newNormal);
    const FaceAxes *newAxes = &FACE_AXES[newFace];

    Square result;
    result.face = newFace;
    result.col = (dot3(newOffset2, newAxes->colAxis) + last) / 2;
    result.row = (dot3(newOffset2, newAxes->rowAxis) + last) / 2;
    return result;
}

static Facing rotateFacing(Face oldFace, Facing facing, Axis axis, int quarterTurns, Face newFace) {
    const FaceAxes *oldAxes = &FACE_AXES[oldFace];
    int dirVec[3];
    switch (facing) {
        case FACING_POS_ROW:
            memcpy(dirVec, oldAxes->rowAxis, sizeof(dirVec));
            break;
        case FACING_NEG_ROW:
            for (int i = 0; i < 3; i++) dirVec[i] = -oldAxes->rowAxis[i];
            break;
        case FACING_POS_COL:
            memcpy(dirVec, oldAxes->colAxis, sizeof(dirVec));
            break;
        case FACING_NEG_COL:
        default:
            for (int i = 0; i < 3; i++) dirVec[i] = -oldAxes->colAxis[i];
            break;
    }

    int rotatedVec[3];
    rotateVec3(dirVec, axis, quarterTurns, rotatedVec);

    const FaceAxes *newAxes = &FACE_AXES[newFace];
    if (dot3(rotatedVec, newAxes->rowAxis) > 0) return FACING_POS_ROW;
    if (dot3(rotatedVec, newAxes->rowAxis) < 0) return FACING_NEG_ROW;
    if (dot3(rotatedVec, newAxes->colAxis) > 0) return FACING_POS_COL;
    return FACING_NEG_COL;
}

/* Real-cube-notation direction correction: rotateVec3's raw +1 quarter-turn
 * (right-hand rule about the world axis) reads as clockwise, viewed from that face's
 * own outward normal, only for the three faces on the negative side of their axis (D,
 * L, B) -- U, R, F sit on the positive side and need the turn run backwards to read as
 * clockwise from their own view. Finalizes the direction pick apps/web/src/game/
 * cubeTurns.ts's OUTER_FACE_DIR/INNER_AXIS_DIR anchor to the WCA-correct convention
 * cubeSim.ts's FACE_MOVES table already used for the literal 3x3x3 puzzle -- this
 * engine's "R" notation and the web client's must turn the same physical way, since
 * turn notation crosses the wire (see docs/engine-contract.md). */
int outerFaceDir(int layer) {
    return layer == 0 ? 1 : -1; // D/L/B (layer 0) match raw; U/R/F (layer BOARD_SIZE-1) invert
}

/* Standard cubing convention for which outer face's direction each inner slice
 * "matches": M matches L, E matches D, S matches F (not B) -- a named convention, not
 * derivable from geometry alone. Mirrors cubeTurns.ts's INNER_AXIS_DIR. */
int innerAxisDir(Axis axis) {
    return axis == AXIS_Z ? -1 : 1; // S matches F (invert); M matches L, E matches D (raw)
}

/* Folds a direction correction into a raw notation quarterTurns value (1 = bare, 3 =
 * prime). Self-inverse -- same formula converts notation->Turn and Turn->notation. */
static int applyDir(int quarterTurns, int dir) {
    return ((quarterTurns * dir) % 4 + 4) % 4;
}

typedef struct { char letter; Axis axis; int layer; } OuterMoveDef;
static const OuterMoveDef OUTER_MOVES[6] = {
    {'U', AXIS_Y, BOARD_SIZE - 1},
    {'D', AXIS_Y, 0},
    {'R', AXIS_X, BOARD_SIZE - 1},
    {'L', AXIS_X, 0},
    {'F', AXIS_Z, BOARD_SIZE - 1},
    {'B', AXIS_Z, 0},
};

/* Inner-layer axis letters. Unlike a standard 3x3 Rubik's cube (one middle slice per
 * axis, M/E/S), this board is BOARD_SIZE layers deep per axis and every layer turns
 * independently -- there is no combined/paired slice move. M/E/S name which axis an
 * inner turn is on; the mandatory depth digit right after the letter (1 to
 * BOARD_SIZE-2) picks exactly one of the inner layers, e.g. "M3" turns only depth 3
 * along the x axis, never depth 3 and 4 together. */
typedef struct { char letter; Axis axis; } InnerAxisDef;
static const InnerAxisDef INNER_AXES[3] = {
    {'M', AXIS_X},
    {'E', AXIS_Y},
    {'S', AXIS_Z},
};

static bool parseTurnNotation(const char *notation, Axis *outAxis, int *outLayer, int *outQuarterTurns) {
    if (notation == NULL || notation[0] == '\0') return false;
    char letter = notation[0];
    int idx = 1;
    Axis axis;
    int layer;
    bool found = false;
    bool isOuter = false;

    for (int i = 0; i < 6 && !found; i++) {
        if (OUTER_MOVES[i].letter == letter) {
            axis = OUTER_MOVES[i].axis;
            layer = OUTER_MOVES[i].layer;
            found = true;
            isOuter = true;
        }
    }
    if (!found) {
        for (int i = 0; i < 3 && !found; i++) {
            if (INNER_AXES[i].letter == letter) {
                char depthChar = notation[idx];
                if (depthChar < '1' || depthChar > '0' + (BOARD_SIZE - 2)) return false; // depth digit is mandatory
                axis = INNER_AXES[i].axis;
                layer = depthChar - '0';
                idx++;
                found = true;
            }
        }
    }
    if (!found) return false;

    // Only 90-degree turns are moves in this game: bare (CW) and prime (CCW). The
    // 180-degree ("2") modifier is deliberately rejected -- it allowed one-move mates
    // from the starting position (see enumerateTurns, which never emits it either).
    int quarterTurns = 1;
    if (notation[idx] == '\'') { quarterTurns = 3; idx++; }
    if (notation[idx] != '\0') return false; // no 180 ("2"), wide ("w"), or other trailing chars

    int dir = isOuter ? outerFaceDir(layer) : innerAxisDir(axis);
    *outAxis = axis;
    *outLayer = layer;
    *outQuarterTurns = applyDir(quarterTurns, dir);
    return true;
}

void applyTurn(CubeBoard *board, const char *notation) {
    Axis axis;
    int layer;
    int quarterTurns;
    if (!parseTurnNotation(notation, &axis, &layer, &quarterTurns)) return;
    applyTurnToBoard(board, axis, layer, quarterTurns);
}

void applyTurnToBoard(CubeBoard *board, Axis axis, int layer, int quarterTurns) {
    /* A layer rotation is a permutation of the squares whose squareDepth equals
     * `layer`. Its size is at most the 4 side faces' edge rows (4*BOARD_SIZE) plus,
     * for an OUTER layer (0 or BOARD_SIZE-1), the whole end-cap face on that side
     * (BOARD_SQUARES more) -- 96 at size 8, 60 at size 6. Applying the rotation as a
     * full-board memcpy plus one boardRecomputeDerivedState rescan per call was the
     * single hottest cost in the search: every generated turn is applied at every
     * node. Instead, snapshot just the layer's squares/pieces, remove their
     * derived-state contributions, write the rotated board directly, and re-add the
     * contributions at their destinations -- ~2*layerSquares hash updates instead of
     * BOARD_FACE_COUNT*BOARD_SQUARES. The background invariant (incremental == full
     * recompute) is cross-checked every step of the random walk in
     * tests/test_derived_state.c. */
    enum { MAX_LAYER_SQUARES = BOARD_SQUARES + 4 * BOARD_SIZE };
    Square sources[MAX_LAYER_SQUARES];
    Square destinations[MAX_LAYER_SQUARES];
    BoardSquare pieces[MAX_LAYER_SQUARES];
    int count = 0;

    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                Square square = {face, row, col};
                if (squareDepth(square, axis) != layer) continue;
                sources[count] = square;
                pieces[count] = board->squares[face][row][col];
                count++;
            }
        }
    }

    // Every old contribution leaves before anything new enters, so a piece rotating
    // into a square another layer piece is vacating can't corrupt the running totals.
    for (int i = 0; i < count; i++) {
        if (pieces[i].occupied) boardRemovePieceContribution(board, sources[i], pieces[i]);
    }
    for (int i = 0; i < count; i++) {
        destinations[i] = rotateSquare(sources[i], axis, quarterTurns);
    }

    for (int i = 0; i < count; i++) {
        BoardSquare piece = pieces[i];
        if (piece.occupied && piece.type == PIECE_PAWN) {
            piece.facing = rotateFacing(sources[i].face, piece.facing, axis, quarterTurns, destinations[i].face);
        }
        board->squares[destinations[i].face][destinations[i].row][destinations[i].col] = piece;
        if (piece.occupied) boardAddPieceContribution(board, destinations[i], piece);
    }
}

int enumerateTurns(Move *outMoves, int maxMoves) {
    int count = 0;
    // Bare (CW) and prime (CCW) only -- a 180-degree turn is not a move in this
    // game (it allowed one-move mates from the starting position), so it is
    // neither generated here nor accepted by parseTurnNotation.
    static const int QUARTER_TURNS[2] = { 1, 3 };

    for (int i = 0; i < 6 && count < maxMoves; i++) {
        for (int m = 0; m < 2 && count < maxMoves; m++) {
            moveMakeTurn(&outMoves[count++], OUTER_MOVES[i].axis, OUTER_MOVES[i].layer, QUARTER_TURNS[m]);
        }
    }
    for (int i = 0; i < 3 && count < maxMoves; i++) {
        for (int depth = 1; depth <= BOARD_SIZE - 2 && count < maxMoves; depth++) {
            for (int m = 0; m < 2 && count < maxMoves; m++) {
                moveMakeTurn(&outMoves[count++], INNER_AXES[i].axis, depth, QUARTER_TURNS[m]);
            }
        }
    }
    return count;
}
