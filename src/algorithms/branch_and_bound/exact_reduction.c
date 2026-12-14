#include "bugshrink/bugshrink.h"

static void search(ReductionContext *ctx, Bitset *subset, size_t next, size_t count)
{
    if (ctx->error || ctx->stopped) return;
    if (cancelled || !remaining_ns(ctx)) { ctx->stopped = true; return; }
    ++ctx->metrics.nodes;
    if (lower_bound(count) >= ctx->count) { ++ctx->metrics.pruned; return; }
    if (next == subset->size) { (void)evaluate_subset(ctx, subset, count, true); return; }
    search(ctx, subset, next + 1, count);
    bit_set(subset, next, true);
    search(ctx, subset, next + 1, count + 1);
    bit_set(subset, next, false);
}

int reduce_branch_and_bound(ReductionContext *ctx)
{
    if (!exact_ready(ctx)) return 1;
    if (remaining_tests(ctx, true) > ctx->count) (void)reduce_greedy(ctx);
    Bitset subset = {0};
    if (!bit_init(&subset, ctx->original->count, false)) { ctx->error = true; return 1; }
    search(ctx, &subset, 0, 0);
    bit_free(&subset);
    exact_finish(ctx);
    return ctx->error || ctx->stopped;
}
