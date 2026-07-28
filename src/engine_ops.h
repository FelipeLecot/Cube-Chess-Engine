#ifndef ENGINE_OPS_H
#define ENGINE_OPS_H

/* Shared JSON-in/JSON-out engine operations used by both the native HTTP adapter
 * (main.c) and the WASM adapter (wasm/bindings.c), so the two entry points can never
 * drift from each other. Each function parses a request JSON string, drives the core
 * engine (board/movegen/search), and returns a malloc'd rendered JSON response string
 * that the caller must free(). */

char *engineLegalMoves(const char *requestJson);
char *engineAnalyze(const char *requestJson);

#endif
