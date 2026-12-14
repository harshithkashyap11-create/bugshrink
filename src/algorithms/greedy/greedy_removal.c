#include "bugshrink/bugshrink.h"

int reduce_greedy(ReductionContext *ctx)
{
    if (ctx->structured) return 0;
    Bitset trial = {0};
    if (!bit_copy(&trial, &ctx->retained)) { ctx->error = true; return 1; }
    for (size_t i = 0; i < trial.size && !ctx->stopped && !ctx->error; ++i) {
        if (!bit_get(&trial, i)) continue;
        bit_set(&trial, i, false);
        if (evaluate_subset(ctx, &trial, ctx->count - 1, false) != FAIL)
            bit_set(&trial, i, true);
    }
    bit_free(&trial);
    return ctx->error || ctx->stopped;
}
