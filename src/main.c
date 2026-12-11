#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "engine_ops.h"
#include "httpserver.h"
#include "search.h"
#include "zobrist.h"
#include "../vendor/cjson/cJSON.h"

static void writeJsonResponse(HttpResponse *res, int statusCode, cJSON *json) {
    res->statusCode = statusCode;
    char *rendered = cJSON_PrintUnformatted(json);
    strncpy(res->body, rendered, sizeof(res->body) - 1);
    res->body[sizeof(res->body) - 1] = '\0';
    free(rendered);
    cJSON_Delete(json);
}

static void writeRawJsonResponse(HttpResponse *res, int statusCode, char *rendered) {
    res->statusCode = statusCode;
    strncpy(res->body, rendered, sizeof(res->body) - 1);
    res->body[sizeof(res->body) - 1] = '\0';
    free(rendered);
}

static void handleHealth(const HttpRequest *req, HttpResponse *res) {
    (void)req;
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "status", "ok");
    writeJsonResponse(res, 200, json);
}

static void handleReady(const HttpRequest *req, HttpResponse *res) {
    /* No downstream dependency yet, so identical to /health. See docs/engine-contract.md. */
    handleHealth(req, res);
}

static void handleLegalMoves(const HttpRequest *req, HttpResponse *res) {
    writeRawJsonResponse(res, 200, engineLegalMoves(req->body));
}

static void handleAnalyze(const HttpRequest *req, HttpResponse *res) {
    writeRawJsonResponse(res, 200, engineAnalyze(req->body));
}

static void handleStop(const HttpRequest *req, HttpResponse *res) {
    (void)req;
    searchRequestStop();
    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "stopping", true);
    writeJsonResponse(res, 200, json);
}

static void handleApplyMove(const HttpRequest *req, HttpResponse *res) {
    /* /apply-move answers 200 even for a rejected move -- the rejection is signaled
     * by the JSON body's "error" field (see engine_ops.h), so the caller can inspect
     * it without a second parse. */
    writeRawJsonResponse(res, 200, engineApplyMove(req->body));
}

int main(void) {
    initZobrist();

    EngineConfig config = loadConfigFromEnv();

    static const Route routes[] = {
        {"GET", "/health", handleHealth, false},
        {"GET", "/ready", handleReady, false},
        {"POST", "/legal-moves", handleLegalMoves, true},
        {"POST", "/analyze", handleAnalyze, true},
        {"POST", "/stop", handleStop, false},
        {"POST", "/apply-move", handleApplyMove, true},
    };

    return runHttpServer(config.host, config.port, routes, sizeof(routes) / sizeof(routes[0]));
}
