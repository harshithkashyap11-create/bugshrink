#include "bugshrink/bugshrink.h"

const char *minimality_name(Minimality minimality)
{
    switch (minimality) {
    case MIN_VERIFIED: return "verified";
    case MIN_REDUCIBLE: return "reducible";
    case MIN_INCONCLUSIVE: return "inconclusive";
    default: return "unchecked";
    }
}

void verify_minimality(ReductionContext *ctx)
{
    Input best;
    if (!input_parse(&best, &ctx->best, ctx->original->format)) {
        ctx->error = true;
        ctx->minimality = MIN_INCONCLUSIVE;
        return;
    }
    Bitset test = {0};
    if (!bit_init(&test, best.count, true)) {
        input_free(&best);
        ctx->error = true;
        ctx->minimality = MIN_INCONCLUSIVE;
        return;
    }
    ctx->minimality = MIN_VERIFIED;
    for (size_t i = 0; i < best.count && !ctx->error; ++i) {
        Bytes candidate = {0};
        bit_set(&test, i, false);
        if (!render_subset(&best, &test, &candidate)) ctx->error = true;
        bit_set(&test, i, true);
        if (ctx->error) { bytes_free(&candidate); ctx->minimality = MIN_INCONCLUSIVE; break; }
        uint64_t invalid_before = ctx->metrics.invalid;
        OracleResult result = evaluate_candidate(ctx, &candidate, false, true, false);
        bytes_free(&candidate);
        if (result == FAIL) { ctx->minimality = MIN_REDUCIBLE; break; }
        if (result == UNRESOLVED && ctx->metrics.invalid == invalid_before)
            ctx->minimality = MIN_INCONCLUSIVE;
        if (ctx->stopped) { ctx->minimality = MIN_INCONCLUSIVE; break; }
    }
    bit_free(&test);
    input_free(&best);
}
