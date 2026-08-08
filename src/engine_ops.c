#include <stdlib.h>

#include "board.h"
#include "engine_ops.h"
#include "move.h"
#include "movegen.h"
#include "search.h"
#include "../vendor/cjson/cJSON.h"

static const char *jsonStringField(cJSON *root, const char *key, const char *fallback) {
    cJSON *field = cJSON_GetObjectItemCaseSensitive(root, key);
    if (field && cJSON_IsString(field)) return field->valuestring;
    return fallback;
}

static bool jsonBoolField(cJSON *root, const char *key, bool fallback) {
    cJSON *field = cJSON_GetObjectItemCaseSensitive(root, key);
    if (field && cJSON_IsBool(field)) return cJSON_IsTrue(field);
    return fallback;
}

/* moveOwed/turnOwed default to true/true (nothing played yet this turn) when omitted,
 * matching the implicit "both owed" behavior every caller got before these fields
 * existed -- see docs/engine-contract.md. */
static void applyOwedFields(cJSON *body, CubeBoard *board) {
    if (!body) return;
    board->moveOwed = jsonBoolField(body, "moveOwed", true);
    board->turnOwed = jsonBoolField(body, "turnOwed", true);
}

static cJSON *moveToJson(const Move *move) {
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "kind", move->kind == MOVE_KIND_PIECE ? "piece" : "layer-turn");
    cJSON_AddStringToObject(json, "notation", move->notation);
    return json;
}

static char *renderAndDelete(cJSON *json) {
    char *rendered = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return rendered;
}

char *engineLegalMoves(const char *requestJson) {
    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";

    CubeBoard board = boardFromPosition(position);
    applyOwedFields(body, &board);
    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", board.position);
    cJSON *movesArray = cJSON_AddArrayToObject(json, "moves");
    for (int i = 0; i < count; i++) {
        cJSON_AddItemToArray(movesArray, moveToJson(&moves[i]));
    }
    cJSON_AddStringToObject(json, "generatedBy", "engine-stub");

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}

char *engineAnalyze(const char *requestJson) {
    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    int depth = 1;
    if (body) {
        cJSON *depthField = cJSON_GetObjectItemCaseSensitive(body, "depth");
        if (depthField && cJSON_IsNumber(depthField)) depth = depthField->valueint;
    }

    CubeBoard board = boardFromPosition(position);
    applyOwedFields(body, &board);
    SearchResult result = performSearch(&board, depth);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", board.position);
    cJSON_AddNumberToObject(json, "depth", depth);
    cJSON_AddNumberToObject(json, "evaluationCentipawns", result.evaluationCentipawns);
    cJSON_AddItemToObject(json, "bestMove", moveToJson(&result.bestMove));
    cJSON_AddNumberToObject(json, "nodesSearched", (double)result.nodesSearched);
    cJSON_AddNumberToObject(json, "timeMs", (double)result.timeMs);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}
