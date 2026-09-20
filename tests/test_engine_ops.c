/* strdup is POSIX, not C11: without this it's implicitly declared as returning int,
 * which truncates the pointer on 64-bit and segfaulted the whole run under gcc/musl
 * (the documented `make test` path via Docker). */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../vendor/cjson/cJSON.h"
#include "../src/engine_ops.h"
#include "../src/search.h"
#include "test_framework.h"

/* White starting layout (mockGame.ts's placeholder): pieces on face F, plus a black
 * king on B so capture-the-king detection doesn't fire spuriously. Castling/en-passant
 * tokens omitted -> "-" "-". */
static const char *START =
    "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/P^P^P^P^P^P^P^P^/RNBKQBNR:"
    "4k3/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w";

/* A pawn one step from F's far edge (b7), white king at home, black king on B. */
static const char *PROMO =
    "8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/1P^6/8/8/8/8/8/4K3:"
    "4k3/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8:8/8/8/8/8/8/8/8 w";

static cJSON *parseResponse(const char *requestJson, char **outRendered) {
    *outRendered = engineApplyMove(requestJson);
    return cJSON_Parse(*outRendered);
}

static char *applyPawnPushAndExtractPosition(void) {
    char request[640];
    snprintf(request, sizeof(request), "{\"position\":\"%s\",\"kind\":\"piece\",\"notation\":\"Fe2e3\"}", START);
    char *rendered = engineApplyMove(request);
    cJSON *json = cJSON_Parse(rendered);
    cJSON *position = cJSON_GetObjectItemCaseSensitive(json, "position");
    char *extracted = cJSON_IsString(position) ? strdup(position->valuestring) : (char *)NULL;
    cJSON_Delete(json);
    free(rendered);
    return extracted;
}

void runEngineOpsTests(void) {
    char request[768];

    /* Legal pawn push: e2->e3 (F face). */
    snprintf(request, sizeof(request), "{\"position\":\"%s\",\"kind\":\"piece\",\"notation\":\"Fe2e3\"}", START);
    char *rendered = NULL;
    cJSON *json = parseResponse(request, &rendered);
    TEST_ASSERT(json != NULL, "apply-move returns parseable JSON for a legal piece move");
    cJSON *position = cJSON_GetObjectItemCaseSensitive(json, "position");
    TEST_ASSERT(cJSON_IsString(position), "apply-move echoes the new position string");
    /* F-face rank for row 1 after the e2 pawn left: four pawns, a gap, three pawns. */
    TEST_ASSERT(cJSON_IsString(position) && strstr(position->valuestring, "P^P^P^P^1P^P^P^") != NULL,
        "the moved pawn left its origin rank");
    cJSON *moveOwed = cJSON_GetObjectItemCaseSensitive(json, "moveOwed");
    TEST_ASSERT(cJSON_IsBool(moveOwed) && cJSON_IsFalse(moveOwed), "a piece move clears moveOwed");
    cJSON *turnOwed = cJSON_GetObjectItemCaseSensitive(json, "turnOwed");
    TEST_ASSERT(cJSON_IsBool(turnOwed) && cJSON_IsTrue(turnOwed), "a piece move leaves turnOwed");
    cJSON *sideToMove = cJSON_GetObjectItemCaseSensitive(json, "sideToMove");
    TEST_ASSERT(cJSON_IsString(sideToMove) && strcmp(sideToMove->valuestring, "white") == 0,
        "sideToMove stays white until the turn completes");
    cJSON *gameOver = cJSON_GetObjectItemCaseSensitive(json, "gameOver");
    TEST_ASSERT(cJSON_IsNull(gameOver), "an ordinary early position is not game over");
    cJSON_Delete(json);
    free(rendered);

    /* Illegal piece move is rejected with an error field. */
    snprintf(request, sizeof(request), "{\"position\":\"%s\",\"kind\":\"piece\",\"notation\":\"Fe1e8\"}", START);
    json = parseResponse(request, &rendered);
    TEST_ASSERT(json != NULL, "rejected move still returns parseable JSON");
    TEST_ASSERT(cJSON_GetObjectItemCaseSensitive(json, "error") != NULL, "illegal move carries an error field");
    cJSON_Delete(json);
    free(rendered);

    /* Completing the turn with a layer turn flips sideToMove and resets both owed. */
    char *midPosition = applyPawnPushAndExtractPosition();
    TEST_ASSERT(midPosition != NULL, "mid-turn position extracted for the turn-completion test");
    snprintf(request, sizeof(request),
        "{\"position\":\"%s\",\"kind\":\"layer-turn\",\"notation\":\"R\",\"moveOwed\":false,\"turnOwed\":true}",
        midPosition);
    free(midPosition);
    json = parseResponse(request, &rendered);
    TEST_ASSERT(json != NULL, "completing layer-turn returns parseable JSON");
    TEST_ASSERT(cJSON_GetObjectItemCaseSensitive(json, "error") == NULL,
        "completing turn with R is legal");
    sideToMove = cJSON_GetObjectItemCaseSensitive(json, "sideToMove");
    TEST_ASSERT(cJSON_IsString(sideToMove) && strcmp(sideToMove->valuestring, "black") == 0,
        "completing both halves flips sideToMove to black");
    moveOwed = cJSON_GetObjectItemCaseSensitive(json, "moveOwed");
    turnOwed = cJSON_GetObjectItemCaseSensitive(json, "turnOwed");
    TEST_ASSERT(cJSON_IsBool(moveOwed) && cJSON_IsTrue(moveOwed), "both owed reset for the next color");
    TEST_ASSERT(cJSON_IsBool(turnOwed) && cJSON_IsTrue(turnOwed), "turnOwed reset for the next color");
    cJSON_Delete(json);
    free(rendered);

    /* A bare 5-char promotion request auto-queens (prefix match). */
    snprintf(request, sizeof(request),
        "{\"position\":\"%s\",\"kind\":\"piece\",\"notation\":\"Fb7b8\",\"moveOwed\":true,\"turnOwed\":false}", PROMO);
    json = parseResponse(request, &rendered);
    TEST_ASSERT(json != NULL, "promotion request parses");
    TEST_ASSERT(cJSON_GetObjectItemCaseSensitive(json, "error") == NULL,
        "bare 5-char promotion request is accepted (auto-queen)");
    position = cJSON_GetObjectItemCaseSensitive(json, "position");
    TEST_ASSERT(cJSON_IsString(position) && strstr(position->valuestring, "Q") != NULL,
        "the pawn promoted to a queen");
    cJSON_Delete(json);
    free(rendered);

    /* Kind mismatch (piece notation sent as layer-turn) is rejected. */
    snprintf(request, sizeof(request), "{\"position\":\"%s\",\"kind\":\"layer-turn\",\"notation\":\"Fe2e3\"}", START);
    json = parseResponse(request, &rendered);
    TEST_ASSERT(cJSON_GetObjectItemCaseSensitive(json, "error") != NULL,
        "piece move sent as layer-turn is rejected");
    cJSON_Delete(json);
    free(rendered);

    /* An absurd caller-supplied depth is clamped, not recursed into a stack overflow.
     * maxTimeMs keeps the test itself fast (only depth 1 is guaranteed to run). */
    snprintf(request, sizeof(request), "{\"position\":\"%s\",\"depth\":100000,\"maxTimeMs\":1}", START);
    rendered = engineAnalyze(request);
    json = cJSON_Parse(rendered);
    TEST_ASSERT(json != NULL, "analyze with an absurd depth still returns parseable JSON");
    cJSON *depthField = cJSON_GetObjectItemCaseSensitive(json, "depth");
    TEST_ASSERT(cJSON_IsNumber(depthField) && depthField->valueint == MAX_SEARCH_DEPTH,
        "a requested depth above MAX_SEARCH_DEPTH is clamped");
    // `depth` echoes the clamped request; `completedDepth` reports what the 1ms budget
    // actually let finish (at most the requested depth, at least the first iteration).
    cJSON *completedField = cJSON_GetObjectItemCaseSensitive(json, "completedDepth");
    TEST_ASSERT(cJSON_IsNumber(completedField) && completedField->valueint >= 1
            && completedField->valueint <= MAX_SEARCH_DEPTH,
        "the response reports the depth the budgeted search actually completed");
    cJSON_Delete(json);
    free(rendered);
}
