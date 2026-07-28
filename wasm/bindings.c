#include <emscripten.h>
#include <stdlib.h>

#include "../src/engine_ops.h"
#include "../src/zobrist.h"

/* Browser-side adapter, mirroring main.c's HTTP handlers but with no socket
 * dependency: both call the same engine_ops.c JSON-in/JSON-out functions, so the
 * native server and the WASM-in-browser build can never disagree about what a
 * request produces. Compiled by `just build-engine-wasm` (see justfile), never by
 * the native Makefile — this file lives outside src/ so the Makefile's src-only
 * wildcard doesn't pick it up. */

EMSCRIPTEN_KEEPALIVE
void wasm_init(void) {
    initZobrist();
}

EMSCRIPTEN_KEEPALIVE
char *wasm_legal_moves(const char *requestJson) {
    return engineLegalMoves(requestJson);
}

EMSCRIPTEN_KEEPALIVE
char *wasm_analyze(const char *requestJson) {
    return engineAnalyze(requestJson);
}

/* JS must call this on every string returned above once it's done reading it
 * (via UTF8ToString) — engine_ops.c's results are malloc'd and otherwise leak in
 * the worker's long-lived heap. */
EMSCRIPTEN_KEEPALIVE
void wasm_free_string(char *ptr) {
    free(ptr);
}
