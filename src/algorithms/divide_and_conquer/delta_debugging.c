#include "bugshrink/bugshrink.h"

static int step(ReductionContext *ctx, size_t granularity, Bitset *trial)
{
    for (unsigned complements = 0; complements < 2; ++complements) {
        /* At granularity two the complements are the same two subsets. */
        if (complements && granularity == 2) break;
        for (size_t chunk = 0; chunk < granularity && !ctx->stopped && !ctx->error; ++chunk) {
            if (!partition(&ctx->retained, granularity, chunk, complements != 0, trial)) continue;
            if (evaluate_subset(ctx, trial, bit_count(trial), false) == FAIL)
                return complements ? 2 : 1;
        }
    }
    return 0;
}

bool ddmin_step(ReductionContext *ctx, size_t granularity)
{
    Bitset trial = {0};
    if (!bit_init(&trial, ctx->retained.size, false)) { ctx->error = true; return false; }
    bool progress = step(ctx, granularity, &trial) != 0;
    bit_free(&trial);
    return progress;
}

int reduce_ddmin(ReductionContext *ctx)
{
    if (ctx->structured || !ctx->count) return 0;
    Bitset trial = {0};
    if (!bit_init(&trial, ctx->retained.size, false)) { ctx->error = true; return 1; }
    (void)evaluate_subset(ctx, &trial, 0, false);
    size_t granularity = 2;
    while (ctx->count >= 2 && !ctx->stopped && !ctx->error) {
        if (granularity > ctx->count) granularity = ctx->count;
        int progress = step(ctx, granularity, &trial);
        if (progress == 1) granularity = 2;
        else if (progress == 2) granularity = granularity > 2 ? granularity - 1 : 2;
        else if (granularity == ctx->count) break;
        else granularity = granularity > ctx->count / 2 ? ctx->count : granularity * 2;
    }
    bit_free(&trial);
    return ctx->error || ctx->stopped;
}
