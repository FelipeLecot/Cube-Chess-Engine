#include "search.h"

#include <string.h>

#include "evaluation.h"
#include "move.h"
#include "movegen.h"
#include "tt.h"
#include "zobrist.h"

#define MIN_EVAL (-1000000)
#define MAX_EVAL 1000000
/* Large penalty for the side with zero legal moves. Deliberately not a rules-correct
 * checkmate/stalemate distinction (see CLAUDE.md's TODO(rules-engine) list) -- this is
 * a search leaf value only, just enough to make the search avoid/seek this state, not
 * a claim that the game is actually over. */
#define LOSS_EVAL (-900000)

static bool sameMove(const Move *a, const Move *b) {
    return a->kind == b->kind && strcmp(a->notation, b->notation) == 0;
}

/* Negamax alpha-beta over half-actions (plies = one piece move OR one layer turn, not
 * one full turn -- see search.h). The one place a naive port of a flat-chess negamax
 * breaks: negamax always negates the child's score and swaps/negates the alpha-beta
 * window, because in standard chess every ply alternates side to move. Here it
 * doesn't -- two consecutive plies within the same turn (the piece-move half and the
 * layer-turn half, in whichever order the mover picks) belong to the SAME side, and
 * board.sideToMove only flips once both halves are done (see move.h's
 * applyMoveToBoard). So only negate/flip the window at a ply where the move actually
 * completed the turn (child.sideToMove != board.sideToMove) -- not at every ply. */
static int negamax(CubeBoard board, int depth, int alpha, int beta, SearchContext *ctx) {
    ctx->nodesSearched++;

    /* The transposition table persists across separate performSearch() calls (it's a
     * module-level static array, not reset per call) -- and the position right after
     * this color's first half-action is almost always already in it, stored as a
     * child node one ply shallower during the very search that just picked that first
     * half-action a moment ago. If a TT cutoff were allowed to fire at the ROOT (depth
     * == ctx->maxDepth), it would return before ever reaching the move-generation loop
     * below, and ctx->bestMove -- only ever assigned inside that loop -- would stay at
     * performSearch's empty-notation placeholder. That reads to callers as "no legal
     * move," which for the second half-action of a turn looks exactly like the search
     * forgetting to make it. So the TT is only allowed to short-circuit non-root
     * nodes; at the root it's still consulted for move ordering below, just never for
     * an early return. */
    bool isRoot = depth == ctx->maxDepth;

    uint64_t hash = zobristHash(&board);
    TTEntry ttEntry;
    bool haveTTEntry = retrieveTranspositionEntry(hash, &ttEntry) != 0;
    if (!isRoot && haveTTEntry && ttEntry.depth >= depth) {
        if (ttEntry.nodeType == NODE_EXACT) {
            return ttEntry.eval;
        } else if (ttEntry.nodeType == NODE_LOWER) {
            if (ttEntry.eval > alpha) alpha = ttEntry.eval;
        } else if (ttEntry.nodeType == NODE_UPPER) {
            if (ttEntry.eval < beta) beta = ttEntry.eval;
        }
        if (alpha >= beta) return ttEntry.eval;
    }

    if (depth == 0) {
        return evaluatePosition(&board);
    }

    Move moves[MAX_LEGAL_MOVES];
    int moveCount = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);
    if (moveCount == 0) {
        return LOSS_EVAL;
    }

    // Move ordering: try the transposition table's recorded best move first.
    if (haveTTEntry) {
        for (int i = 0; i < moveCount; i++) {
            if (sameMove(&moves[i], &ttEntry.bestMove)) {
                Move swap = moves[0];
                moves[0] = moves[i];
                moves[i] = swap;
                break;
            }
        }
    }

    int origAlpha = alpha;
    int best = MIN_EVAL;
    Move bestMoveHere = moves[0];

    for (int i = 0; i < moveCount; i++) {
        CubeBoard child = board;
        applyMoveToBoard(&child, &moves[i]);
        bool turnCompleted = (child.sideToMove != board.sideToMove);

        int score = turnCompleted
            ? -negamax(child, depth - 1, -beta, -alpha, ctx)
            :  negamax(child, depth - 1,  alpha,  beta, ctx);

        if (score > best) {
            best = score;
            bestMoveHere = moves[i];
            if (depth == ctx->maxDepth) ctx->bestMove = moves[i];
        }
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }

    TTEntry newEntry;
    newEntry.zobristKey = hash;
    newEntry.depth = depth;
    newEntry.eval = best;
    newEntry.bestMove = bestMoveHere;
    if (best <= origAlpha) newEntry.nodeType = NODE_UPPER;
    else if (best >= beta) newEntry.nodeType = NODE_LOWER;
    else newEntry.nodeType = NODE_EXACT;
    storeTranspositionEntry(&newEntry);

    return best;
}

SearchResult performSearch(const CubeBoard *board, int depth) {
    if (depth < 1) depth = 1;

    SearchContext ctx;
    ctx.nodesSearched = 0;
    ctx.bestMove.kind = MOVE_KIND_PIECE;
    ctx.bestMove.notation[0] = '\0';
    ctx.maxDepth = 0;
    ctx.onDepthComplete = NULL;

    int eval = 0;
    for (int d = 1; d <= depth; d++) {
        ctx.maxDepth = d;
        eval = negamax(*board, d, MIN_EVAL, MAX_EVAL, &ctx);
        if (ctx.onDepthComplete) ctx.onDepthComplete(&ctx, d);
    }

    SearchResult result;
    result.bestMove = ctx.bestMove;
    result.evaluationCentipawns = eval;
    result.nodesSearched = ctx.nodesSearched;
    result.timeMs = 0; // TODO(rules-engine): wall-clock timing not wired up yet
    return result;
}
