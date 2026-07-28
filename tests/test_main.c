#include <stdio.h>

#include "test_framework.h"

int testFailureCount = 0;
int testCount = 0;

void runBoardTests(void);

int main(void) {
    printf("Running engine test suite...\n");

    runBoardTests();

    printf("%d assertions, %d failures\n", testCount, testFailureCount);
    return testFailureCount > 0 ? 1 : 0;
}
