#include <stdio.h>

#include "test_framework.h"

int testFailureCount = 0;
int testCount = 0;

void runBoardTests(void);
void runFaceAxesTests(void);
void runCubeTurnsTests(void);
void runMoveTests(void);
void runPieceMovesTests(void);

int main(void) {
    printf("Running engine test suite...\n");

    runBoardTests();
    runFaceAxesTests();
    runCubeTurnsTests();
    runMoveTests();
    runPieceMovesTests();

    printf("%d assertions, %d failures\n", testCount, testFailureCount);
    return testFailureCount > 0 ? 1 : 0;
}
