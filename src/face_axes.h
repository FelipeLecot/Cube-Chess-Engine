#ifndef FACE_AXES_H
#define FACE_AXES_H

#include "board.h"

typedef enum { AXIS_X = 0, AXIS_Y = 1, AXIS_Z = 2 } Axis;

typedef struct {
    int normal[3];
    int colAxis[3];
    int rowAxis[3];
} FaceAxes;

/* Shared geometric truth for the cube, ported from
 * apps/web/src/game/faceAxes.ts -- which world axis each face points along, and
 * which world axis each face's row/col walks along. Indexed by Face. */
extern const FaceAxes FACE_AXES[BOARD_FACE_COUNT];

Face faceFromNormal(const int normal[3]);

#endif
