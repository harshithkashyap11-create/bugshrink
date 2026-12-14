#include "bugshrink/bugshrink.h"

static double productivity(size_t before, size_t after, uint64_t executions)
{
    return executions ? (double)(before - after) / (double)executions : 0.0;
}

int reduce_adaptive(ReductionContext *ctx)
{
    bool verbose = ctx->config->verbose && !ctx->config->quiet;
    double recent = 0.0;
    unsigned stagnant = 0;
    size_t granularity = 2;
    for (unsigned round = 0; !ctx->structured && ctx->count > 32 && round < 8 &&
         !ctx->stopped && !ctx->error; ++round) {
        size_t before = ctx->count;
        uint64_t executions = ctx->metrics.targets;
        (void)ddmin_step(ctx, granularity);
        double rate = productivity(before, ctx->count, ctx->metrics.targets - executions);
        if (verbose)
            fprintf(stderr, "[ .. ] Adaptive coarse %zu, removed %zu, productivity %.3f\n",
                    granularity, before - ctx->count, rate);
        if (rate == 0.0) ++stagnant;
        else stagnant = 0;
        if (stagnant >= 2 || (rate > 0 && recent > 0 && rate < recent / 2.0)) {
            recent = rate;
            break;
        }
        if (before == ctx->count) granularity *= 2;
        else granularity = 2;
        if (granularity > ctx->count) break;
        recent = rate;
    }

    unsigned completed = ctx->structured ? 3u : 0u;
    while (!ctx->stopped && !ctx->error) {
        const char *reason = "";
        Algorithm next = choose_strategy(ctx, completed, recent, stagnant, &reason);
        if (next == ALGORITHM_COUNT) break;
        if (verbose) fprintf(stderr, "%s[ .. ]%s Adaptive selected %s (%s)\n",
                             console_color(stderr, ctx->config, TONE_ACTIVE),
                             console_color(stderr, ctx->config, TONE_RESET), algorithms[next].name, reason);
        size_t before = ctx->count;
        uint64_t runs = ctx->metrics.targets;
        (void)algorithms[next].run(ctx);
        recent = productivity(before, ctx->count, ctx->metrics.targets - runs);
        if (verbose) fprintf(stderr, "[ .. ] Adaptive productivity %.3f elements/target\n", recent);
        if (next == EXHAUSTIVE) completed |= 2u;
        else if (next == HIERARCHICAL) completed |= 5u;
        else completed |= 1u;
    }
    return ctx->error || ctx->stopped;
}
