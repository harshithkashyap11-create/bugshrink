#include "bugshrink/bugshrink.h"

static bool can_afford_exact(const ReductionContext *ctx)
{
    size_t n = ctx->original->count;
    if (n > 12 || n > ctx->config->exact_limit || ctx->structured) return false;
    uint64_t candidates = UINT64_C(1) << n;
    uint64_t repeat = ctx->config->repeat_tests;
    uint64_t expected = candidates * repeat * (ctx->config->custom ? 2u : 1u);
    if (expected > remaining_tests(ctx, true)) return false;
    if (!ctx->metrics.targets) return true;
    uint64_t average = ctx->metrics.target_ns / ctx->metrics.targets;
    return !average || expected <= remaining_ns(ctx) / average;
}

Algorithm choose_strategy(const ReductionContext *ctx, unsigned completed, double productivity,
                          unsigned stagnant, const char **reason)
{
    bool structured_format = ctx->original->format != TEXT;
    if (!(completed & 1u) && !ctx->structured && ctx->count) {
        if (ctx->count <= 32) {
            *reason = "small current input";
            return ITERATIVE;
        }
        if (structured_format && productivity == 0.0 && stagnant && remaining_tests(ctx, true) < 32) {
            *reason = "coarse trials stalled and few executions remain";
            return HIERARCHICAL;
        }
        *reason = productivity > 0 ? "coarse trials made progress" : "coarse trials stalled";
        return DDMIN;
    }
    if (!(completed & 2u) && !ctx->optimal && ctx->count && can_afford_exact(ctx)) {
        *reason = "estimated exact search fits the remaining budget";
        return EXHAUSTIVE;
    }
    if (!(completed & 4u) && structured_format) {
        *reason = "structured edits available";
        return HIERARCHICAL;
    }
    return ALGORITHM_COUNT;
}
