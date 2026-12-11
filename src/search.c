#include "search.h"

#include <string.h>
#include <time.h>

#include "attacks.h"
#include "evaluation.h"
#include "move.h"
#include "movegen.h"
#include "piece_moves.h"
#include "tt.h"
#include "zobrist.h"

#define MIN_EVAL (-1000000)
#define MAX_EVAL 1000000

/* Decisive-result scoring: MATE_SCORE is the eval the WINNER sees for having just
 * captured the opponent's king; a win still `ply` plies away scores MATE_SCORE - ply,
 * so the search prefers faster wins and delays losing. The name predates capture-the-
 * king (this engine used to declare a winner via checkmate, i.e. zero legal
 * completions while in check) and is kept as-is rather than renamed throughout --
 * what it encodes now is "distance to a forced king capture," win or loss. Must sit
 * comfortably inside [MIN_EVAL, MAX_EVAL], with MATE_BOUND far enough below it that
 * any real win/loss score (ply < 128 in practice) still clears the bound -- that
 * threshold is what tells TT store/probe apart an ordinary eval from a
 * distance-encoded one. */
#define MATE_SCORE 500000
#define MATE_BOUND (MATE_SCORE - 4096)

/* Quiescence search: how many extra capture/promotion plies past the horizon are
 * allowed while resolving pending exchanges. Bounded so a position with a long chain
 * of available captures can't recurse unboundedly. */
#define MAX_QUIESCENCE_PLY 8

/* Check extensions may push the effective searched depth at most this far past the
 * requested maxDepth. */
#define CHECK_EXTENSION_PLY_CAP 8

/* Aspiration windows: once iterative deepening has a score, narrow each iteration's
 * window around it; a miss falls back to a full-window re-search. Half-width in
 * centipawns -- one pawn is plenty for adjacent-depth score movement here. */
#define ASPIRATION_WINDOW 100
#define ASPIRATION_MIN_DEPTH 4

/* Killer-move bookkeeping is indexed by ply; check extensions can push plies past
 * maxDepth, so the table is oversized and clamped rather than exact. */
#define KILLER_PLY_CAP 24

/* Abort-time sampling granularity: the wall clock is only read when nodesSearched is
 * a multiple of this, bounding timer overhead to ~nothing while still aborting within
 * a few thousand nodes (~a few ms) of the deadline. */
#define TIME_CHECK_NODE_INTERVAL 2048

static long long currentTimeMs(void) {
#if defined(__MINGW32__) || defined(__MINGW64__)
    return (long long)((clock() * 1000LL) / CLOCKS_PER_SEC);
#else
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
#endif
}

/* Mate scores are distance-encoded (MATE_SCORE - ply), so their raw values only make
 * sense at one specific distance from the root. Before storing, rebase to
 * node-relative form (distance from THIS position); after probing, convert back to
 * root-relative. Without this, an entry cached as "mate in 3" from one root leaks
 * into another subtree at a different depth and reports a bogus mate distance there. */
int searchEvalToNodeRelative(int eval, int ply) {
    if (eval > MATE_BOUND) return eval + ply;
    if (eval < -MATE_BOUND) return eval - ply;
    return eval;
}

int searchEvalFromNodeRelative(int eval, int ply) {
    if (eval > MATE_BOUND) return eval - ply;
    if (eval < -MATE_BOUND) return eval + ply;
    return eval;
}

/* ---- Move ordering ---- */

/* MVV-LVA: most-valuable-victim first, least-valuable-attacker breaks ties -- the
 * classic cheap heuristic that captures (the moves most likely to produce cutoffs)
 * get searched early. Promotions score like big wins too. Quiet moves fall back to a
 * per-side history table. */
static int victimValue(const CubeBoard *board, const Move *move) {
    BoardSquare target = boardGetSquare(board, moveToSquare(move));
    if (!target.occupied) return 0;
    static const int VALUES[6] = { 100, 320, 330, 500, 900, 20000 };
    return VALUES[target.type];
}

static int attackerValue(const CubeBoard *board, const Move *move) {
    BoardSquare mover = boardGetSquare(board, moveFromSquare(move));
    if (!mover.occupied) return 0;
    static const int VALUES[6] = { 100, 320, 330, 500, 900, 20000 };
    return VALUES[mover.type];
}

static bool isCaptureMove(const CubeBoard *board, const Move *move) {
    if (move->kind != MOVE_KIND_PIECE) return false;
    Square to = moveToSquare(move);
    BoardSquare target = boardGetSquare(board, to);
    BoardSquare mover = boardGetSquare(board, moveFromSquare(move));
    if (target.occupied && mover.occupied && target.color != mover.color) return true;
    // En passant lands on an empty square.
    return mover.type == PIECE_PAWN && !target.occupied && board->hasEnPassantTarget
        && SQUARE_INDEX(board->enPassantTarget) == move->toIdx;
}

/* Killer moves: quiet moves that just caused a beta cutoff AT THIS PLY. Layer turns
 * are always quiet, and with ~72 of them per ply they were previously ordered by a
 * history table that starts empty every search -- i.e. effectively arbitrary -- which
 * made the turn-heavy half of the tree search many full-window re-searches. Killers
 * are the cheap per-ply signal they otherwise lack (measured ~8x on depth-3
 * turn-only searches). Two slots per ply is the classic setup. */
static int killerRank(const SearchContext *ctx, int ply, const Move *move) {
    int p = ply < KILLER_PLY_CAP ? ply : KILLER_PLY_CAP - 1;
    if (moveEquals(move, &ctx->killers[p][0])) return 8000; // below captures (10000+)
    if (moveEquals(move, &ctx->killers[p][1])) return 7999;
    return -1;
}

static void recordKillerMove(SearchContext *ctx, int ply, const Move *move) {
    if (ply >= KILLER_PLY_CAP) return;
    ctx->killers[ply][1] = ctx->killers[ply][0];
    ctx->killers[ply][0] = *move;
}

static int moveScore(const SearchContext *ctx, const CubeBoard *board,
                     const Move *move, const Move *ttMove, int ply) {
    if (ttMove && moveEquals(move, ttMove)) return 1 << 30;
    if (move->kind == MOVE_KIND_LAYER_TURN) {
        // Turns are usually quiet but numerous (~72); below captures/promotions.
        int kr = killerRank(ctx, ply, move);
        if (kr >= 0) return kr;
        return ctx->history[board->sideToMove][move->toIdx];
    }
    int score = ctx->history[board->sideToMove][move->fromIdx];
    if (move->promotion != MOVE_NO_PROMOTION) score += 5000 + (int)move->promotion * 10;
    if (isCaptureMove(board, move)) {
        score += 10000 + victimValue(board, move) * 10 - attackerValue(board, move) / 10;
    }
    return score;
}

static void orderMoves(SearchContext *ctx, const CubeBoard *board,
                       Move *moves, int count, const Move *ttMove, int ply) {
    // Score every move ONCE, then selection-sort on those precomputed integers. The
    // previous version called moveScore (board lookups, isCaptureMove, killer/history
    // probes) for every (i,j) pair in the inner loop -- O(n^2) expensive evaluations
    // per node, which profiling showed dominated total search time for this engine's
    // ~120-160-move branching factor. The sort is still O(n^2) comparisons, but each
    // is now a plain int compare. n <= MAX_LEGAL_MOVES, and only the front of the
    // list is consumed before a cutoff ends the loop anyway.
    int scores[MAX_LEGAL_MOVES];
    for (int i = 0; i < count; i++) {
        scores[i] = moveScore(ctx, board, &moves[i], ttMove, ply);
    }
    for (int i = 0; i < count - 1; i++) {
        int bestIdx = i;
        for (int j = i + 1; j < count; j++) {
            if (scores[j] > scores[bestIdx]) bestIdx = j;
        }
        if (bestIdx != i) {
            Move tmp = moves[i];
            moves[i] = moves[bestIdx];
            moves[bestIdx] = tmp;
            int tmpScore = scores[i];
            scores[i] = scores[bestIdx];
            scores[bestIdx] = tmpScore;
        }
    }
}

/* Negamax alpha-beta over half-actions (plies = one piece move OR one layer turn, not
 * one full turn -- see search.h). The one place a naive port of a flat-chess negamax
 * breaks: negamax always negates the child's score and swaps/negates the alpha-beta
 * window, because in standard chess every ply alternates side to move. Here it
 * doesn't -- two consecutive plies within the same turn (the piece-move half and the
 * layer-turn half, in whichever order the mover picks) belong to the SAME side, and
 * board.sideToMove only flips once both halves are done (see move.h's
 * applyMoveToBoard). So only negate/flip the window at a ply where the move actually
 * completed the turn (child.sideToMove != board.sideToMove) -- not at every ply.
 * The same asymmetry shapes PVS: the null-window re-search trick applies only along
 * turn-completing plies (window negated), while same-side plies keep the window
 * orientation and null-window on (alpha, alpha+1). */
static int quiescence(CubeBoard board, int qdepth, int alpha, int beta, SearchContext *ctx);

static volatile int g_stopRequested = 0;

void searchRequestStop(void) {
    g_stopRequested = 1;
}

static int negamax(CubeBoard board, int depth, int ply, int alpha, int beta, SearchContext *ctx) {
    ctx->nodesSearched++;

    /* Time-budget abort: sampled every TIME_CHECK_NODE_INTERVAL nodes. Once flagged,
     * every frame unwinds immediately -- the in-flight iteration is garbage (partial
     * alpha-beta results) and performSearch discards it wholesale; TT stores are
     * suppressed while aborted so the poisoned subtree can't pollute the table. */
    if (!ctx->aborted && g_stopRequested && ctx->maxDepth > 1) {
        ctx->aborted = true;
    }
    if (!ctx->aborted && ctx->abortAllowed &&
        (ctx->nodesSearched & (TIME_CHECK_NODE_INTERVAL - 1)) == 0 &&
        currentTimeMs() >= ctx->deadlineMs) {
        ctx->aborted = true;
    }
    if (ctx->aborted) return 0;

    /* The transposition table persists across separate performSearch() calls (it's a
     * module-level static array, not reset per call) -- and the position right after
     * this color's first half-action is almost always already in it, stored as a
     * child node one ply shallower during the very search that just picked that first
     * half-action a moment ago. If a TT cutoff were allowed to fire at the ROOT, it
     * would return before ever reaching the move-generation loop below, and
     * ctx->bestMove -- only ever assigned inside that loop -- would stay at
     * performSearch's empty placeholder. That reads to callers as "no legal move,"
     * which for the second half-action of a turn looks exactly like the search
     * forgetting to make it. So the TT is only allowed to short-circuit non-root
     * nodes; at the root it's still consulted for move ordering below, just never for
     * an early return. Root identity is tracked by ply (not depth == maxDepth) so the
     * check extension below -- which can raise a node's effective depth -- can't make
     * some interior node think it's the root, or vice versa. */
    bool isRoot = ply == 0;

    /* Capture-the-king terminal condition: if the side to move has no king, they've
     * already lost -- some earlier half-action captured it. Checked before anything
     * else (TT probe, move generation) since it's the cheapest possible test and, per
     * board.h's hasKing/kingSquare, an O(1) read. Distance-encoded via `ply` exactly
     * like a mate score used to be, so the search still prefers a king capture sooner
     * over one further down the tree. This can be the ROOT itself (performSearch
     * called on an already-decided position) -- root or not, there's no move to find,
     * so ctx->bestMove is correctly left at performSearch's empty placeholder. */
    if (!board.hasKing[board.sideToMove]) {
        return -(MATE_SCORE - ply);
    }

    uint64_t hash = board.hash;
    TTEntry ttEntry;
    bool haveTTEntry = retrieveTranspositionEntry(hash, &ttEntry) != 0;
    if (!isRoot && haveTTEntry && ttEntry.depth >= depth) {
        int ttEval = searchEvalFromNodeRelative(ttEntry.eval, ply);
        if (ttEntry.nodeType == NODE_EXACT) {
            return ttEval;
        } else if (ttEntry.nodeType == NODE_LOWER) {
            if (ttEval > alpha) alpha = ttEval;
        } else if (ttEntry.nodeType == NODE_UPPER) {
            if (ttEval < beta) beta = ttEval;
        }
        if (alpha >= beta) return ttEval;
    }

    // Check extension: while in check, look one ply deeper (capped so a long series
    // of checks can't recurse unboundedly) -- check is no longer illegal to leave, but
    // it's still tactically sharp (the position is one capture away from a king hunt),
    // so it's worth the deeper look. kingInCheck reads the board's cached king square
    // -- cheap enough for every node.
    bool inCheck = false;
    if (depth > 0 || ply < ctx->maxDepth + CHECK_EXTENSION_PLY_CAP) {
        inCheck = kingInCheck(&board, board.sideToMove);
        if (inCheck && ply > 0 && ply < ctx->maxDepth + CHECK_EXTENSION_PLY_CAP) depth++;
    }

    if (depth <= 0) {
        // Horizon: hand off to quiescence so a leaf reached mid-exchange isn't
        // evaluated with material hanging (the static eval would happily score a
        // recapture that hasn't happened yet).
        return quiescence(board, MAX_QUIESCENCE_PLY, alpha, beta, ctx);
    }

    Move moves[MAX_LEGAL_MOVES];
    int moveCount = generateLegalMoves(&board, moves, MAX_LEGAL_MOVES);
    if (moveCount == 0) {
        /* Under capture-the-king rules, check never blocks a move (see movegen.h), so
         * this is no longer "checkmate" -- it's the rare case of a side with a king
         * still on the board but genuinely zero legal piece moves or layer turns
         * (layer turns being ~always available makes this edge case unlikely, but not
         * provably impossible). Scored as a flat draw, same as the classic stalemate
         * verdict, regardless of `inCheck`: a side that's out of moves while in check
         * hasn't lost here the way it would in standard chess -- only an actual king
         * capture (the hasKing check above) counts as a loss now. */
        return 0;
    }

    orderMoves(ctx, &board, moves, moveCount,
               haveTTEntry ? &ttEntry.bestMove : NULL, ply);

    int origAlpha = alpha;
    int best = MIN_EVAL;
    Move bestMoveHere = moves[0];

    for (int i = 0; i < moveCount; i++) {
        CubeBoard child = board;
        applyMoveToBoard(&child, &moves[i]);
        bool turnCompleted = (child.sideToMove != board.sideToMove);

        int score;
        if (turnCompleted) {
            if (i == 0) {
                score = -negamax(child, depth - 1, ply + 1, -beta, -alpha, ctx);
            } else {
                // PVS scout: null-window probe first, re-search only on a fail-high.
                score = -negamax(child, depth - 1, ply + 1, -alpha - 1, -alpha, ctx);
                if (score > alpha && score < beta) {
                    score = -negamax(child, depth - 1, ply + 1, -beta, -alpha, ctx);
                }
            }
        } else {
            if (i == 0) {
                score = negamax(child, depth - 1, ply + 1, alpha, beta, ctx);
            } else {
                score = negamax(child, depth - 1, ply + 1, alpha, alpha + 1, ctx);
                if (score > alpha && score < beta) {
                    score = negamax(child, depth - 1, ply + 1, alpha, beta, ctx);
                }
            }
        }

        if (score > best) {
            best = score;
            bestMoveHere = moves[i];
            // ply (not depth) identifies the root: a check extension can raise an
            // interior node's effective depth to maxDepth, and letting it write
            // ctx->bestMove would report one of ITS moves as the root's choice.
            if (ply == 0) ctx->bestMove = moves[i];
        }
        if (best > alpha) alpha = best;
        if (alpha >= beta) {
            // History bonus for quiet moves that caused a cutoff -- they ordered last
            // this time; next time they should come earlier.
            if (moves[i].kind == MOVE_KIND_PIECE && !isCaptureMove(&board, &moves[i])) {
                ctx->history[board.sideToMove][moves[i].fromIdx] += depth * depth;
            } else if (moves[i].kind == MOVE_KIND_LAYER_TURN) {
                ctx->history[board.sideToMove][moves[i].toIdx] += depth * depth;
                recordKillerMove(ctx, ply, &moves[i]);
            }
            break;
        }
    }

    TTEntry newEntry;
    newEntry.zobristKey = hash;
    newEntry.depth = depth;
    newEntry.eval = searchEvalToNodeRelative(best, ply);
    newEntry.nodeType = best <= origAlpha ? NODE_UPPER : (best >= beta ? NODE_LOWER : NODE_EXACT);
    newEntry.bestMove = bestMoveHere;
    // An aborted subtree's evals came from cut-off alpha-beta results -- storing them
    // would poison the table for later iterations and later searches.
    if (!ctx->aborted) storeTranspositionEntry(&newEntry);

    return best;
}

/* Quiescence search: at the horizon, resolve forced capture/promotion sequences
 * before trusting the static eval. Without this, a depth-N leaf reached mid-exchange
 * scores material that is actually about to be recaptured -- the classic horizon
 * effect. Only capturing piece-moves (and promoting pawn moves, which radically
 * change material) are explored; quiet moves end the line with a stand-pat eval.
 *
 * Mirrors negamax's rules faithfully where it matters:
 *  - the same turn-completion negation rule (two half-actions of one turn belong to
 *    the same side -- see negamax's doc comment);
 *  - the same capture-the-king terminal condition (see negamax's hasKing check) --
 *    quiescence can absolutely reach a position with a captured king now (a capture
 *    move onto the king's square is an ordinary pseudo-legal capture, see
 *    piece_moves.c, no longer prevented by any self-check filtering), so it needs the
 *    identical guard, not the old "can't happen" assumption;
 *  - no TT use: quiescence nodes aren't stored or probed (their values depend on the
 *    alpha-beta window in ways the main TT's depth semantics don't model). */
static int quiescence(CubeBoard board, int qdepth, int alpha, int beta, SearchContext *ctx) {
    ctx->nodesSearched++;

    // Same time-budget unwinding as negamax (value discarded either way).
    if (ctx->aborted) return 0;

    if (!board.hasKing[board.sideToMove]) {
        // Same terminal condition as negamax's hasKing check: the side to move has
        // already lost its king. Not distance-encoded by ply the way negamax's is --
        // qdepth is bounded (MAX_QUIESCENCE_PLY), so this only ever fires within that
        // short horizon and a flat MATE_SCORE is precise enough.
        return -MATE_SCORE;
    }

    // Stand-pat: the FULL static eval (material + piece-square + mobility + king
    // safety, see evaluation.c). It used to call evaluatePositionLight, which was
    // added when the full eval's two pseudo-movegens per node dominated search time --
    // but that change also silently dropped the eval's king-safety and mobility terms
    // from the search entirely (evaluatePosition had no remaining caller), so a leaf
    // whose king was about to be captured scored like a safe one and materially
    // identical cube-turn choices were indistinguishable at the horizon. Move ordering
    // is now ~4x faster (see orderMoves), which pays for the richer stand-pat.
    int standPat = evaluatePosition(&board);
    if (standPat >= beta) return standPat;
    if (standPat > alpha) alpha = standPat;

    if (qdepth <= 0) return standPat;

    Move moves[MAX_LEGAL_MOVES];
    // Captures-only generation: strictly cheaper than generating every quiet move and
    // filtering afterward (quiet promotions are included by the generator).
    int moveCount = board.moveOwed
        ? generateCaptureMoves(&board, board.sideToMove, moves, MAX_LEGAL_MOVES)
        : 0;

    int best = standPat;
    for (int i = 0; i < moveCount; i++) {
        Square from = moveFromSquare(&moves[i]);
        BoardSquare mover = boardGetSquare(&board, from);
        if (!mover.occupied) continue;

        CubeBoard child = board;
        applyMoveToBoard(&child, &moves[i]);

        bool turnCompleted = (child.sideToMove != board.sideToMove);
        int score = turnCompleted
            ? -quiescence(child, qdepth - 1, -beta, -alpha, ctx)
            :  quiescence(child, qdepth - 1,  alpha,  beta, ctx);

        if (score > best) best = score;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }
    return best;
}

SearchResult performSearch(const CubeBoard *board, int depth) {
    return performSearchWithTime(board, depth, 0);
}

SearchResult performSearchWithTime(const CubeBoard *board, int depth, long maxTimeMs) {
    g_stopRequested = 0;
    if (depth < 1) depth = 1;
    if (depth > MAX_SEARCH_DEPTH) depth = MAX_SEARCH_DEPTH;

    SearchContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.maxDepth = 0;
    ctx.timeBudgetMs = maxTimeMs > 0 ? (long long)maxTimeMs : 0;

    int eval = 0;
    /* The completed-iteration snapshot: an aborted iteration's ctx.bestMove/eval are
     * partial alpha-beta results and must never reach the caller, so whatever the
     * last fully-finished iteration produced is what gets reported. The very first
     * iteration is never abortable (see abortAllowed below), so haveCompleted is
     * always true by the time any abort can happen -- the fallback line after the
     * loop is pure belt-and-braces. */
    int completedEval = 0;
    int completedDepth = 0;
    Move completedBest;
    memset(&completedBest, 0, sizeof(completedBest));
    bool haveCompleted = false;

    long long searchStartMs = currentTimeMs();
    for (int d = 1; d <= depth; d++) {
        ctx.maxDepth = d;
        // The budget only arms once one iteration has completed: even a near-zero
        // budget must yield a real bestMove (a root with zero moves produces none
        // anyway, but that's a game-over fact, not a timeout).
        ctx.abortAllowed = haveCompleted && ctx.timeBudgetMs > 0;
        ctx.deadlineMs = searchStartMs + ctx.timeBudgetMs;
        ctx.aborted = false;
        if (d >= ASPIRATION_MIN_DEPTH) {
            // Aspiration window around the previous iteration's score; a miss means
            // the score moved more than expected -- redo the iteration with the full
            // window rather than trust a bounded result.
            int lo = eval - ASPIRATION_WINDOW;
            int hi = eval + ASPIRATION_WINDOW;
            eval = negamax(*board, d, 0, lo, hi, &ctx);
            if (!ctx.aborted && (eval <= lo || eval >= hi)) {
                eval = negamax(*board, d, 0, MIN_EVAL, MAX_EVAL, &ctx);
            }
        } else {
            eval = negamax(*board, d, 0, MIN_EVAL, MAX_EVAL, &ctx);
        }
        if (ctx.aborted) break;
        completedEval = eval;
        completedBest = ctx.bestMove;
        completedDepth = d;
        haveCompleted = true;
        if (ctx.onDepthComplete) ctx.onDepthComplete(&ctx, d);
    }

    SearchResult result;
    result.bestMove = haveCompleted ? completedBest : ctx.bestMove;
    result.evaluationCentipawns = haveCompleted ? completedEval : eval;
    result.completedDepth = haveCompleted ? completedDepth : 0;
    result.nodesSearched = ctx.nodesSearched;
    result.timeMs = (long)(currentTimeMs() - searchStartMs);
    return result;
}

