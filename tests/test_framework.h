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

/* ---- Packed-move helpers (see move.h -- moves carry data now, not strings) ---- */

#include "../src/move.h"
#include "../src/cube_turns.h"

/* Renders a packed Move into wire notation for assertion messages/comparisons. */
static inline void testMoveNotation(const Move *m, char out[16]) {
    moveToNotation(m, out);
}

static inline int testMoveIs(const Move *m, const char *notation) {
    char buf[16];
    moveToNotation(m, buf);
    return strcmp(buf, notation) == 0;
}

static inline int anyMoveIs(const Move *moves, int count, const char *notation) {
    for (int i = 0; i < count; i++) {
        if (testMoveIs(&moves[i], notation)) return 1;
    }
    return 0;
}

/* Builds a packed Move from wire notation (piece moves via the decoder; layer turns
 * by looking the string up in enumerateTurns' table). */
static inline bool moveFromNotation(const char *notation, Move *out) {
    Square from, to;
    PieceType promo;
    if (moveDecodePieceMoveFull(notation, &from, &to, &promo)) {
        moveMakePiece(out, from, to, strlen(notation) == 6 ? promo : MOVE_NO_PROMOTION);
        return true;
    }
    Move turns[72];
    int n = enumerateTurns(turns, 72);
    for (int i = 0; i < n; i++) {
        if (testMoveIs(&turns[i], notation)) {
            *out = turns[i];
            return true;
        }
    }
    return false;
}

/* True if the Move is still performSearch's zero-initialized "no move" placeholder
 * (a never-generated shape -- no legal move goes from a square to itself). */
static inline int moveEqualsEmpty(const Move *m) {
    Move zero;
    memset(&zero, 0, sizeof(zero));
    return moveEquals(m, &zero);
}

#endif

