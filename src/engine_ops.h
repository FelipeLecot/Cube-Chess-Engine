#ifndef ENGINE_OPS_H
#define ENGINE_OPS_H

/* Shared JSON-in/JSON-out engine operations used by both the native HTTP adapter
 * (main.c) and the WASM adapter (wasm/bindings.c), so the two entry points can never
 * drift from each other. Each function parses a request JSON string, drives the core
 * engine (board/movegen/search), and returns a malloc'd rendered JSON response string
 * that the caller must free(). */

char *engineLegalMoves(const char *requestJson);
char *engineAnalyze(const char *requestJson);

/* Validates a requested half-action against the position's legal moves and, if legal,
 * applies it server-side: the authoritative path for games played over the API (see
 * routes/game.rs). Request: {position, kind: "piece"|"layer-turn", notation,
 * moveOwed?, turnOwed?}. Response on success: {position (new), sideToMove, moveOwed,
 * turnOwed, gameOver, winner, inCheck}. On an illegal/unknown move:
 * {"error": "illegal-or-unknown-move"} -- callers should treat that field's presence
 * as rejection. */
char *engineApplyMove(const char *requestJson);

#endif
