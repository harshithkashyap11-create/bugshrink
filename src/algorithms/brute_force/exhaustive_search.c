#include "bugshrink/bugshrink.h"

static void combinations(ReductionContext *ctx, Bitset *subset, size_t start,
                         size_t left, size_t cardinality)
{
    if (ctx->error || ctx->stopped || cardinality >= ctx->count) return;
    ++ctx->metrics.nodes;
    if (!left) { (void)evaluate_subset(ctx, subset, cardinality, true); return; }
    for (size_t i = start; i <= subset->size - left && !ctx->error && !ctx->stopped &&
         cardinality < ctx->count; ++i) {
        bit_set(subset, i, true);
        combinations(ctx, subset, i + 1, left - 1, cardinality);
        bit_set(subset, i, false);
    }
}

int reduce_exhaustive(ReductionContext *ctx)
{
    if (!exact_ready(ctx)) return 1;
    Bitset subset = {0};
    if (!bit_init(&subset, ctx->original->count, false)) { ctx->error = true; return 1; }
    for (size_t size = 0; size < ctx->count && !ctx->stopped && !ctx->error; ++size)
        combinations(ctx, &subset, 0, size, size);
    bit_free(&subset);
    exact_finish(ctx);
    return ctx->error || ctx->stopped;
}
