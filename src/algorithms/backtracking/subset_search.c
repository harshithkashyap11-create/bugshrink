#include "bugshrink/bugshrink.h"

static void traverse(ReductionContext *ctx, Bitset *subset, size_t next, size_t count)
{
    if (ctx->error || ctx->stopped || !ctx->count) return;
    if (cancelled || !remaining_ns(ctx)) { ctx->stopped = true; return; }
    ++ctx->metrics.nodes;
    if (next == subset->size) {
        if (count < ctx->count) (void)evaluate_subset(ctx, subset, count, true);
        return;
    }
    traverse(ctx, subset, next + 1, count);
    bit_set(subset, next, true);
    traverse(ctx, subset, next + 1, count + 1);
    bit_set(subset, next, false);
}

int reduce_backtracking(ReductionContext *ctx)
{
    if (!exact_ready(ctx)) return 1;
    Bitset subset = {0};
    if (!bit_init(&subset, ctx->original->count, false)) { ctx->error = true; return 1; }
    traverse(ctx, &subset, 0, 0);
    bit_free(&subset);
    exact_finish(ctx);
    return ctx->error || ctx->stopped;
}
