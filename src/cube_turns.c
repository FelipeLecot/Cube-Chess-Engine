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
    const FaceAxes *axes = &FACE_AXES[square.face];
    int idx = (int)axis;
    int normal2 = axes->normal[idx] * 7;
    int col2 = axes->colAxis[idx] * (2 * square.col - 7);
    int row2 = axes->rowAxis[idx] * (2 * square.row - 7);
    return (normal2 + col2 + row2 + 7) / 2;
}

Square rotateSquare(Square square, Axis axis, int quarterTurns) {
    const FaceAxes *axes = &FACE_AXES[square.face];
    int offset2[3];
    for (int i = 0; i < 3; i++) {
        offset2[i] = axes->colAxis[i] * (2 * square.col - 7) + axes->rowAxis[i] * (2 * square.row - 7);
    }

    int newNormal[3];
    rotateVec3(axes->normal, axis, quarterTurns, newNormal);
    int newOffset2[3];
    rotateVec3(offset2, axis, quarterTurns, newOffset2);

    Face newFace = faceFromNormal(newNormal);
    const FaceAxes *newAxes = &FACE_AXES[newFace];

    Square result;
    result.face = newFace;
    result.col = (dot3(newOffset2, newAxes->colAxis) + 7) / 2;
    result.row = (dot3(newOffset2, newAxes->rowAxis) + 7) / 2;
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

typedef struct { char letter; Axis axis; int layer; int wideLayer; } OuterMoveDef;
static const OuterMoveDef OUTER_MOVES[6] = {
    {'U', AXIS_Y, 7, 6},
    {'D', AXIS_Y, 0, 1},
    {'R', AXIS_X, 7, 6},
    {'L', AXIS_X, 0, 1},
    {'F', AXIS_Z, 7, 6},
    {'B', AXIS_Z, 0, 1},
};

typedef struct { char letter; Axis axis; } SliceMoveDef;
static const SliceMoveDef SLICE_MOVES[3] = {
    {'M', AXIS_X},
    {'E', AXIS_Y},
    {'S', AXIS_Z},
};

static bool parseTurnNotation(const char *notation, Axis *outAxis, int outLayers[2], int *outLayerCount, int *outQuarterTurns) {
    if (notation == NULL || notation[0] == '\0') return false;
    char letter = notation[0];
    int idx = 1;
    bool wide = false;
    if (notation[idx] == 'w') { wide = true; idx++; }
    int quarterTurns = 1;
    if (notation[idx] == '\'') quarterTurns = 3;
    else if (notation[idx] == '2') quarterTurns = 2;

    for (int i = 0; i < 3; i++) {
        if (SLICE_MOVES[i].letter == letter) {
            if (wide) return false;
            *outAxis = SLICE_MOVES[i].axis;
            outLayers[0] = 3;
            outLayers[1] = 4;
            *outLayerCount = 2;
            *outQuarterTurns = quarterTurns;
            return true;
        }
    }
    for (int i = 0; i < 6; i++) {
        if (OUTER_MOVES[i].letter == letter) {
            *outAxis = OUTER_MOVES[i].axis;
            outLayers[0] = OUTER_MOVES[i].layer;
            if (wide) {
                outLayers[1] = OUTER_MOVES[i].wideLayer;
                *outLayerCount = 2;
            } else {
                *outLayerCount = 1;
            }
            *outQuarterTurns = quarterTurns;
            return true;
        }
    }
    return false;
}

void applyTurn(CubeBoard *board, const char *notation) {
    Axis axis;
    int layers[2];
    int layerCount;
    int quarterTurns;
    if (!parseTurnNotation(notation, &axis, layers, &layerCount, &quarterTurns)) return;

    BoardSquare snapshot[BOARD_FACE_COUNT][BOARD_SIZE][BOARD_SIZE];
    memcpy(snapshot, board->squares, sizeof(snapshot));

    for (int faceIndex = 0; faceIndex < BOARD_FACE_COUNT; faceIndex++) {
        Face face = (Face)faceIndex;
        for (int row = 0; row < BOARD_SIZE; row++) {
            for (int col = 0; col < BOARD_SIZE; col++) {
                Square square = {face, row, col};
                int depth = squareDepth(square, axis);
                bool inLayer = false;
                for (int i = 0; i < layerCount; i++) {
                    if (layers[i] == depth) { inLayer = true; break; }
                }
                if (!inLayer) continue;

                BoardSquare source = snapshot[face][row][col];
                Square destination = rotateSquare(square, axis, quarterTurns);
                if (source.occupied && source.type == PIECE_PAWN) {
                    source.facing = rotateFacing(face, source.facing, axis, quarterTurns, destination.face);
                }
                board->squares[destination.face][destination.row][destination.col] = source;
            }
        }
    }
    boardRefreshPosition(board);
}

int enumerateTurns(Move *outMoves, int maxMoves) {
    int count = 0;
    const char *modifiers[3] = { "", "'", "2" };

    for (int i = 0; i < 6 && count < maxMoves; i++) {
        for (int wide = 0; wide <= 1 && count < maxMoves; wide++) {
            for (int m = 0; m < 3 && count < maxMoves; m++) {
                outMoves[count].kind = MOVE_KIND_LAYER_TURN;
                snprintf(outMoves[count].notation, sizeof(outMoves[count].notation), "%c%s%s",
                         OUTER_MOVES[i].letter, wide ? "w" : "", modifiers[m]);
                count++;
            }
        }
    }
    for (int i = 0; i < 3 && count < maxMoves; i++) {
        for (int m = 0; m < 3 && count < maxMoves; m++) {
            outMoves[count].kind = MOVE_KIND_LAYER_TURN;
            snprintf(outMoves[count].notation, sizeof(outMoves[count].notation), "%c%s",
                     SLICE_MOVES[i].letter, modifiers[m]);
            count++;
        }
    }
    return count;
}
