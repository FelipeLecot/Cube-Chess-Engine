#include "test_framework.h"
#include "../src/board.h"
#include "../src/face_axes.h"

static void expectVec(const int actual[3], int x, int y, int z, const char *message) {
    TEST_ASSERT(actual[0] == x && actual[1] == y && actual[2] == z, message);
}

void runFaceAxesTests(void) {
    expectVec(FACE_AXES[FACE_F].normal, 0, 0, 1, "F normal");
    expectVec(FACE_AXES[FACE_F].colAxis, 1, 0, 0, "F colAxis");
    expectVec(FACE_AXES[FACE_F].rowAxis, 0, 1, 0, "F rowAxis");

    expectVec(FACE_AXES[FACE_B].normal, 0, 0, -1, "B normal");
    expectVec(FACE_AXES[FACE_B].colAxis, -1, 0, 0, "B colAxis");
    expectVec(FACE_AXES[FACE_B].rowAxis, 0, 1, 0, "B rowAxis");

    expectVec(FACE_AXES[FACE_U].normal, 0, 1, 0, "U normal");
    expectVec(FACE_AXES[FACE_U].colAxis, 1, 0, 0, "U colAxis");
    expectVec(FACE_AXES[FACE_U].rowAxis, 0, 0, -1, "U rowAxis");

    expectVec(FACE_AXES[FACE_D].normal, 0, -1, 0, "D normal");
    expectVec(FACE_AXES[FACE_D].colAxis, 1, 0, 0, "D colAxis");
    expectVec(FACE_AXES[FACE_D].rowAxis, 0, 0, 1, "D rowAxis");

    expectVec(FACE_AXES[FACE_R].normal, 1, 0, 0, "R normal");
    expectVec(FACE_AXES[FACE_R].colAxis, 0, 0, -1, "R colAxis");
    expectVec(FACE_AXES[FACE_R].rowAxis, 0, 1, 0, "R rowAxis");

    expectVec(FACE_AXES[FACE_L].normal, -1, 0, 0, "L normal");
    expectVec(FACE_AXES[FACE_L].colAxis, 0, 0, 1, "L colAxis");
    expectVec(FACE_AXES[FACE_L].rowAxis, 0, 1, 0, "L rowAxis");

    Face faces[6] = { FACE_U, FACE_D, FACE_F, FACE_B, FACE_L, FACE_R };
    for (int i = 0; i < 6; i++) {
        TEST_ASSERT(faceFromNormal(FACE_AXES[faces[i]].normal) == faces[i], "faceFromNormal round-trips");
    }
}
