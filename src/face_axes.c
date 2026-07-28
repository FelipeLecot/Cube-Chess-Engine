#include "face_axes.h"

const FaceAxes FACE_AXES[BOARD_FACE_COUNT] = {
    [FACE_U] = { {0, 1, 0}, {1, 0, 0}, {0, 0, -1} },
    [FACE_D] = { {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
    [FACE_F] = { {0, 0, 1}, {1, 0, 0}, {0, 1, 0} },
    [FACE_B] = { {0, 0, -1}, {-1, 0, 0}, {0, 1, 0} },
    [FACE_L] = { {-1, 0, 0}, {0, 0, 1}, {0, 1, 0} },
    [FACE_R] = { {1, 0, 0}, {0, 0, -1}, {0, 1, 0} },
};

Face faceFromNormal(const int normal[3]) {
    for (int i = 0; i < BOARD_FACE_COUNT; i++) {
        const int *candidate = FACE_AXES[i].normal;
        if (candidate[0] == normal[0] && candidate[1] == normal[1] && candidate[2] == normal[2]) {
            return (Face)i;
        }
    }
    return FACE_U;
}
