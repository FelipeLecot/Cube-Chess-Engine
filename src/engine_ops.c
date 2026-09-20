#include <stdlib.h>
#include <string.h>

#include "attacks.h"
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
    char notation[16];
    moveToNotation(move, notation); // packed move -> wire string, only here at the JSON boundary
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "kind", move->kind == MOVE_KIND_PIECE ? "piece" : "layer-turn");
    cJSON_AddStringToObject(json, "notation", notation);
    return json;
}

/* Capture-the-king game-over detection (see docs/engine-contract.md, movegen.h): a
 * position is decided the instant either king is missing from the board -- checked
 * directly via board->hasKing, independent of whose turn it is or move generation,
 * since a captured king means the capturing half-action already ended the game right
 * then. Only if BOTH kings are still present do we fall back to generateLegalMoves:
 * zero legal completions there is the rare true-stalemate edge case (see search.c's
 * negamax, same two facts, same "draw" verdict). Also adds `winner` (redundant with
 * gameOver + sideToMove, but removes an easy-to-get-backward inference from every
 * caller) and `inCheck` (informational only now that check never blocks a move --
 * still useful for the UI to highlight a king in danger). */
static void addGameOverField(cJSON *json, const CubeBoard *board) {
    if (!board->hasKing[COLOR_WHITE] || !board->hasKing[COLOR_BLACK]) {
        cJSON_AddStringToObject(json, "gameOver", "king-captured");
        cJSON_AddStringToObject(json, "winner", board->hasKing[COLOR_WHITE] ? "white" : "black");
        cJSON_AddBoolToObject(json, "inCheck", false); // moot: the game is already over
        return;
    }

    cJSON_AddBoolToObject(json, "inCheck", kingInCheck(board, board->sideToMove));

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(board, moves, MAX_LEGAL_MOVES);
    if (count > 0) {
        cJSON_AddNullToObject(json, "gameOver");
        cJSON_AddNullToObject(json, "winner");
        return;
    }
    cJSON_AddStringToObject(json, "gameOver", "draw");
    cJSON_AddNullToObject(json, "winner");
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
    addGameOverField(json, &board);
    cJSON_AddStringToObject(json, "generatedBy", "engine-stub");

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}

char *engineApplyMove(const char *requestJson) {
    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    const char *kind = body ? jsonStringField(body, "kind", "") : "";
    const char *notation = body ? jsonStringField(body, "notation", "") : "";

    CubeBoard board = boardFromPosition(position);
    applyOwedFields(body, &board);

    Move moves[MAX_LEGAL_MOVES];
    int count = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);

    /* Match the requested notation against the generated legal moves. A bare 5-char
     * piece request (human auto-queens, see docs/engine-contract.md) matches the
     * matching 6-char promotion variant by prefix; exact match always wins. */
    const Move *exact = NULL;
    const Move *prefix = NULL;
    size_t notationLen = strlen(notation);
    bool requestIsTurn = strcmp(kind, "layer-turn") == 0;
    for (int i = 0; i < count; i++) {
        if ((moves[i].kind == MOVE_KIND_LAYER_TURN) != requestIsTurn) continue;
        char candidate[16];
        moveToNotation(&moves[i], candidate);
        if (strcmp(candidate, notation) == 0) {
            exact = &moves[i];
            break;
        }
        if (!prefix && notationLen == 5 && strlen(candidate) == 6 && strncmp(candidate, notation, 5) == 0) {
            prefix = &moves[i];
        }
    }
    const Move *match = exact ? exact : prefix;

    if (!match) {
        cJSON *error = cJSON_CreateObject();
        cJSON_AddStringToObject(error, "error", "illegal-or-unknown-move");
        if (body) cJSON_Delete(body);
        return renderAndDelete(error);
    }

    applyMoveToBoard(&board, match);
    boardRefreshPosition(&board);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", board.position);
    cJSON_AddStringToObject(json, "sideToMove", board.sideToMove == COLOR_WHITE ? "white" : "black");
    cJSON_AddBoolToObject(json, "moveOwed", board.moveOwed);
    cJSON_AddBoolToObject(json, "turnOwed", board.turnOwed);
    addGameOverField(json, &board);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}

char *engineAnalyze(const char *requestJson) {
    cJSON *body = cJSON_Parse(requestJson);
    const char *position = body ? jsonStringField(body, "position", "") : "";
    int depth = 1;
    long maxTimeMs = 0; // 0 = unlimited (the pre-budget behavior)
    if (body) {
        cJSON *depthField = cJSON_GetObjectItemCaseSensitive(body, "depth");
        if (depthField && cJSON_IsNumber(depthField)) depth = depthField->valueint;
        cJSON *timeField = cJSON_GetObjectItemCaseSensitive(body, "maxTimeMs");
        if (timeField && cJSON_IsNumber(timeField)) maxTimeMs = (long)timeField->valuedouble;
    }
    // Clamp here (not just inside the search) so the echoed depth is the real bound.
    if (depth < 1) depth = 1;
    if (depth > MAX_SEARCH_DEPTH) depth = MAX_SEARCH_DEPTH;

    CubeBoard board = boardFromPosition(position);
    applyOwedFields(body, &board);
    SearchResult result = performSearchWithTime(&board, depth, maxTimeMs);

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "position", board.position);
    cJSON_AddNumberToObject(json, "depth", depth);
    // The depth the search ACTUALLY finished (see search.h). Equal to `depth` when it
    // ran to completion; lower when maxTimeMs cut the last iteration short. Puzzle
    // verification must key on this, never on the echoed requested `depth`.
    cJSON_AddNumberToObject(json, "completedDepth", result.completedDepth);
    cJSON_AddNumberToObject(json, "evaluationCentipawns", result.evaluationCentipawns);
    cJSON_AddItemToObject(json, "bestMove", moveToJson(&result.bestMove));
    addGameOverField(json, &board);
    cJSON_AddNumberToObject(json, "nodesSearched", (double)result.nodesSearched);
    cJSON_AddNumberToObject(json, "timeMs", (double)result.timeMs);

    if (body) cJSON_Delete(body);
    return renderAndDelete(json);
}
