#include "bugshrink/bugshrink.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *oracle_name(OracleResult result)
{
    if (result == FAIL) return "FAIL";
    if (result == PASS) return "PASS";
    return "UNRESOLVED";
}

static bool contains(const Bytes *bytes, const char *signature)
{
    size_t size = strlen(signature);
    if (size > bytes->len) return false;
    for (size_t i = 0; i <= bytes->len - size; ++i)
        if (!size || !memcmp(bytes->data + i, signature, size)) return true;
    return false;
}

OracleResult classify(const Config *config, const ProcessResult *result)
{
    if (result->kind == INTERRUPTED || result->kind == LAUNCH_ERROR || result->kind == RUN_ERROR ||
        result->deadline_limited) return UNRESOLVED;
    bool built_in = config->expect_exit >= 0 || config->expect_signal > 0 || config->expect_timeout ||
                    config->expect_stdout || config->expect_stderr;
    if (config->custom && !built_in) return FAIL;

    bool status_matches;
    if (config->expect_timeout) status_matches = result->kind == TIMED_OUT;
    else if (config->expect_signal) status_matches = result->kind == SIGNALED && result->code == config->expect_signal;
    else status_matches = result->kind == EXITED && (config->expect_exit < 0 || result->code == config->expect_exit);

    bool stdout_matches = !config->expect_stdout || contains(&result->out, config->expect_stdout);
    bool stderr_matches = !config->expect_stderr || contains(&result->err, config->expect_stderr);
    if (status_matches && stdout_matches && stderr_matches) return FAIL;
    if (status_matches && ((!stdout_matches && result->out_cut) ||
                           (!stderr_matches && result->err_cut))) return UNRESOLVED;
    return result->kind == EXITED && result->code == 0 ? PASS : UNRESOLVED;
}

static ProcessResult execute(ReductionContext *ctx, char *const *args, bool target)
{
    ++ctx->metrics.executions;
    const Config *config = ctx->config;
    ProcessResult result = run_process(args, config->timeout_ms * UINT64_C(1000000), remaining_ns(ctx), config);
    if (target) {
        ++ctx->metrics.targets;
        ctx->metrics.target_ns += result.wall_ns;
        if (result.rss_kib > ctx->metrics.target_rss_kib) ctx->metrics.target_rss_kib = result.rss_kib;
    }
    if (result.deadline_limited || result.kind == INTERRUPTED) ctx->stopped = true;
    return result;
}

static OracleResult custom(ReductionContext *ctx, const char *candidate, const ProcessResult *target)
{
    if (cancelled || !remaining_ns(ctx)) { ctx->stopped = true; return UNRESOLVED; }
    char out_path[128], err_path[128], exit_or_signal[32];
    snprintf(out_path, sizeof(out_path), "%s/stdout", ctx->workspace);
    snprintf(err_path, sizeof(err_path), "%s/stderr", ctx->workspace);
    snprintf(exit_or_signal, sizeof(exit_or_signal), "%d", target->code);
    const char *kind = target->kind == EXITED ? "exit" : (target->kind == SIGNALED ? "signal" : "timeout");
    char *args[] = {
        (char *)ctx->config->custom, (char *)candidate, (char *)kind, exit_or_signal, out_path, err_path,
        target->out_cut ? "1" : "0", target->err_cut ? "1" : "0", NULL
    };
    if (!write_bytes(out_path, &target->out) || !write_bytes(err_path, &target->err)) {
        ctx->error = true;
        return UNRESOLVED;
    }
    ProcessResult result = execute(ctx, args, false);
    OracleResult verdict = UNRESOLVED;
    if (result.kind == EXITED) {
        if (result.code == 0) verdict = PASS;
        if (result.code == 1) verdict = FAIL;
    }
    process_free(&result);
    unlink(out_path);
    unlink(err_path);
    return verdict;
}

static bool restore_candidate(ReductionContext *ctx, const char *path, const Bytes *bytes)
{
    if ((!unlink(path) || errno == ENOENT) && write_bytes(path, bytes)) return true;
    perror("candidate");
    ctx->error = true;
    return false;
}

OracleResult run_oracle(ReductionContext *ctx, const char *candidate, const Bytes *bytes)
{
    const Config *config = ctx->config;
    char **args = calloc(config->target_count + 1, sizeof(*args));
    if (!args) { ctx->error = true; return UNRESOLVED; }
    for (size_t i = 0; i < config->target_count; ++i) {
        const char *arg = config->target[i];
        args[i] = !strcmp(arg, "{input}") ? (char *)candidate : config->target[i];
    }

    OracleResult first = UNRESOLVED;
    bool consistent = true;
    for (size_t i = 0; i < config->repeat_tests; ++i) {
        if (cancelled || !remaining_ns(ctx)) { ctx->stopped = true; consistent = false; break; }
        if (!restore_candidate(ctx, candidate, bytes)) { consistent = false; break; }
        ProcessResult process = execute(ctx, args, true);
        OracleResult verdict = classify(config, &process);
        if (verdict == FAIL && config->custom) {
            verdict = restore_candidate(ctx, candidate, bytes) ?
                      custom(ctx, candidate, &process) : UNRESOLVED;
        }
        if (config->verbose && !config->quiet && i < 4 && verdict == UNRESOLVED)
            fprintf(stderr, "[ ? ] Oracle unresolved (process kind %d, status %d)\n", process.kind, process.code);
        process_free(&process);
        if (i == 0) first = verdict;
        else if (verdict != first) consistent = false;
        if (ctx->error) break;
    }
    free(args);
    return consistent ? first : UNRESOLVED;
}
