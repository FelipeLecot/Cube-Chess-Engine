#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <string.h>

extern int testFailureCount;
extern int testCount;

#define TEST_ASSERT(condition, message) \
    do { \
        testCount++; \
        if (!(condition)) { \
            testFailureCount++; \
            printf("FAIL: %s (%s:%d)\n", message, __FILE__, __LINE__); \
        } \
    } while (0)

#define TEST_ASSERT_EQ_INT(actual, expected, message) \
    do { \
        testCount++; \
        int _actual = (actual); \
        int _expected = (expected); \
        if (_actual != _expected) { \
            testFailureCount++; \
            printf("FAIL: %s: expected %d, got %d (%s:%d)\n", message, _expected, _actual, __FILE__, __LINE__); \
        } \
    } while (0)

#define TEST_ASSERT_EQ_STR(actual, expected, message) \
    do { \
        testCount++; \
        const char *_actual = (actual); \
        const char *_expected = (expected); \
        if (strcmp(_actual, _expected) != 0) { \
            testFailureCount++; \
            printf("FAIL: %s: expected \"%s\", got \"%s\" (%s:%d)\n", message, _expected, _actual, __FILE__, __LINE__); \
        } \
    } while (0)

#endif
