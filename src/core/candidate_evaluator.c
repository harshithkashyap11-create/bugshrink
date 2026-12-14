#include "bugshrink/bugshrink.h"

#include <errno.h>
#include <unistd.h>

static bool valid_structure(ReductionContext *context, const Bytes *candidate)
{
    const Input *original = context->original;
    if (original->format == TEXT) return true;
    Input parsed;
    errno = 0;
    if (!input_parse(&parsed, candidate, original->format)) {
        if (errno == ENOMEM) context->error = true;
        return false;
    }
    bool valid = json_kept_key(&parsed, context->config->keep_json_key);
    if (original->format == CSV && original->records.len) {
        const Span *header = vec_at(&original->records, 0);
        const Span *candidate_header = vec_at(&parsed.records, 0);
        valid = valid && candidate_header && candidate_header->end == header->end &&
                parsed.columns == original->columns;
        for (size_t i = 0; valid && i < header->end; ++i)
            valid = candidate->data[i] == original->raw->data[i];
    }
    if (original->format == JSON && context->config->keep_json_key)
        valid = valid && parsed.root->kind == original->root->kind;
    input_free(&parsed);
    return valid;
}

OracleResult evaluate_candidate(ReductionContext *ctx, const Bytes *candidate,
                                bool fresh, bool reserve, bool baseline)
{
    ++ctx->metrics.evaluations;
    OracleResult result = UNRESOLVED;
    if (cancelled || !remaining_ns(ctx)) { ctx->stopped = true; goto complete; }
    if (!valid_structure(ctx, candidate)) { ++ctx->metrics.invalid; goto complete; }

    bool cached = !ctx->config->no_cache && ctx->config->repeat_tests == 1;
    uint64_t hash = 0;
    if (cached) {
        hash = hash_bytes(candidate);
        if (!fresh) {
            ++ctx->metrics.cache_lookups;
            if (cache_get(&ctx->cache, candidate, hash, &result)) {
                ++ctx->metrics.cache_hits;
                goto complete;
            }
        }
    }
    uint64_t cost = ctx->config->repeat_tests * (ctx->config->custom ? 2u : 1u);
    if (remaining_tests(ctx, reserve) < cost) {
        ctx->stopped = true;
        goto complete;
    }

    char path[128];
    snprintf(path, sizeof(path), "%s/candidate.%s", ctx->workspace,
             ctx->original->format == TEXT ? "txt" : format_name(ctx->original->format));
    result = run_oracle(ctx, path, candidate);
    if (unlink(path) && errno != ENOENT && !cancelled) ctx->error = true;
    if (cached && (!fresh || baseline) && result != UNRESOLVED)
        cache_put(&ctx->cache, candidate, hash, result);

complete:
    if (result == UNRESOLVED) ++ctx->metrics.unresolved;
    return result;
}

static void accepted(ReductionContext *ctx)
{
    ++ctx->metrics.accepted;
    if (ctx->config->verbose && !ctx->config->quiet)
        fprintf(stderr, "%s[ OK ]%s Accepted %zu elements, %zu bytes\n",
                console_color(stderr, ctx->config, TONE_SUCCESS), console_color(stderr, ctx->config, TONE_RESET),
                ctx->count, ctx->best.len);
    if (ctx->config->checkpoint && !checkpoint_save(ctx)) {
        perror("checkpoint");
        ctx->error = true;
    }
}

OracleResult evaluate_subset(ReductionContext *ctx, const Bitset *subset, size_t count, bool exact)
{
    Bytes candidate = {0};
    if (count >= ctx->count) return PASS;
    if (!render_subset(ctx->original, subset, &candidate)) {
        bytes_free(&candidate);
        ctx->error = true;
        return UNRESOLVED;
    }
    uint64_t invalid_before = ctx->metrics.invalid;
    OracleResult result = evaluate_candidate(ctx, &candidate, false, true, false);
    if (result == FAIL) {
        if (!bit_copy(&ctx->retained, subset)) {
            bytes_free(&candidate);
            ctx->error = true;
            return UNRESOLVED;
        }
        bytes_free(&ctx->best);
        ctx->best = candidate;
        ctx->count = count;
        accepted(ctx);
    } else {
        bytes_free(&candidate);
        ++ctx->metrics.rejected;
        if (exact && result == UNRESOLVED && invalid_before == ctx->metrics.invalid &&
            count < ctx->smallest_unknown)
            ctx->smallest_unknown = count;
    }
    return result;
}

void accept_structured(ReductionContext *ctx, Bytes *candidate, size_t count)
{
    bytes_free(&ctx->best);
    ctx->best = *candidate;
    *candidate = (Bytes){0};
    ctx->optimal = false;
    ctx->count = count;
    ctx->structured = true;
    accepted(ctx);
}
