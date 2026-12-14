#include "bugshrink/bugshrink.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

volatile sig_atomic_t cancelled;

bool context_init(ReductionContext *ctx, const Config *config, const Input *original)
{
    *ctx = (ReductionContext){
        .config = config, .original = original, .count = original->count, .final = UNRESOLVED,
        .started_ns = monotonic_ns(), .smallest_unknown = SIZE_MAX
    };
    if (!bit_init(&ctx->retained, original->count, true) || !bytes_copy(&ctx->best, original->raw))
        return false;
    char directory[] = "/tmp/bugshrink.XXXXXX";
    if (!mkdtemp(directory)) return false;
    ctx->workspace = strdup(directory);
    if (!ctx->workspace) { rmdir(directory); return false; }
    return true;
}

void context_free(ReductionContext *context)
{
    if (context->workspace) {
        if (rmdir(context->workspace))
            perror("removing temporary workspace");
        free(context->workspace);
    }
    bytes_free(&context->best);
    bit_free(&context->retained);
    cache_free(&context->cache);
}

int reduction_run(ReductionContext *ctx, bool resume)
{
    const Config *cfg = ctx->config;
    OracleResult original = evaluate_candidate(ctx, ctx->original->raw, true, false, true);
    if (original != FAIL) {
        if (!cfg->quiet)
            fprintf(stderr, "[ !! ] Original verification %s\n", oracle_name(original));
        return ctx->error ? 4 : (ctx->stopped ? 5 : 3);
    }
    if (resume) {
        OracleResult saved = evaluate_candidate(ctx, &ctx->best, true, false, true);
        if (saved != FAIL) {
            if (!cfg->quiet) fprintf(stderr, "[ !! ] Checkpoint candidate verification %s\n", oracle_name(saved));
            return ctx->error ? 4 : (ctx->stopped ? 5 : 3);
        }
    }
    ctx->baseline_verified = true;
    if (cfg->checkpoint && !checkpoint_save(ctx)) { perror("checkpoint"); return 4; }
    if (!cfg->quiet && cfg->verbose) fprintf(stderr, "[ OK ] Original failure verified\n");

    int status = algorithms[cfg->algorithm].run(ctx);
    if (!ctx->error && (cfg->verify_minimality || cfg->algorithm == ITERATIVE))
        verify_minimality(ctx);
    if (!cancelled && remaining_ns(ctx) &&
        remaining_tests(ctx, false) >= cfg->repeat_tests * (cfg->custom ? 2u : 1u)) {
        ctx->final_attempted = true;
        ctx->final = evaluate_candidate(ctx, &ctx->best, true, false, false);
    }
    if (ctx->final != FAIL) {
        ctx->optimal = false;
        if (ctx->minimality == MIN_VERIFIED) ctx->minimality = MIN_INCONCLUSIVE;
    }
    if (cfg->checkpoint && !checkpoint_save(ctx)) { perror("checkpoint"); ctx->error = true; }
    if (ctx->error) return 4;
    if (ctx->final_attempted && ctx->final != FAIL && !ctx->stopped) return 3;
    if (ctx->final != FAIL || ctx->stopped || ctx->search_cutoff || status) return 5;
    return 0;
}
