#include "bugshrink/bugshrink.h"

#include <inttypes.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

static uint64_t self_peak_rss(void)
{
    struct rusage process;
    if (getrusage(RUSAGE_SELF, &process) || process.ru_maxrss <= 0) return 0;
    return (uint64_t)process.ru_maxrss;
}

static double milliseconds(uint64_t ns)
{
    return (double)ns / 1000000.0;
}

static double hit_rate(const Counters *metrics)
{
    return metrics->cache_lookups ? (double)metrics->cache_hits * 100.0 / (double)metrics->cache_lookups : 0.0;
}

void print_summary(const ReductionContext *ctx, const char *output, const char *report)
{
    if (ctx->config->quiet) return;
    const char *active = console_color(stdout, ctx->config, TONE_ACTIVE);
    const char *success = console_color(stdout, ctx->config, TONE_SUCCESS);
    const char *reset = console_color(stdout, ctx->config, TONE_RESET);
    const char *info = console_color(stdout, ctx->config, TONE_INFO);
    printf("\n%sBugShrink %s%s | %s%s%s\n", active, BS_VERSION, reset, info,
           algorithms[ctx->config->algorithm].name, reset);
    printf("Elements            %zu -> %zu (%.2f%% removed)\n", ctx->original->count, ctx->count,
           calculate_metrics(ctx->original->count, ctx->count));
    printf("Bytes               %zu -> %zu (%.2f%% removed)\n", ctx->original->raw->len, ctx->best.len,
           calculate_metrics(ctx->original->raw->len, ctx->best.len));
    printf("Process executions  %" PRIu64 " (%" PRIu64 " target)\n", ctx->metrics.executions, ctx->metrics.targets);
    printf("Cache hits          %" PRIu64 " (%.2f%%)\n", ctx->metrics.cache_hits, hit_rate(&ctx->metrics));
    printf("Elapsed time        %.3f ms\n", milliseconds(elapsed_ns(ctx)));
    printf("Peak RSS            %" PRIu64 " KiB BugShrink, %" PRIu64 " KiB target\n",
           self_peak_rss(), ctx->metrics.target_rss_kib);
    printf("Deletion minimality %s\n", minimality_name(ctx->minimality));
    if (ctx->optimal) printf("Exact optimum       %zu elements\n", ctx->count);
    else if (algorithms[ctx->config->algorithm].exact) puts("Exact optimum       unproven");
    if (ctx->stopped || ctx->search_cutoff) puts("Search              incomplete");
    if (output) printf("Output              %s\n", output);
    if (report) printf("Report              %s\n", report);
    if (ctx->final == FAIL) printf("%s[ OK ]%s Final failure verification passed\n", success, reset);
    else printf("[ !! ] Final failure verification %s\n", ctx->final_attempted ? oracle_name(ctx->final) : "not run");
}

bool json_report(const ReductionContext *ctx, Bytes *buffer)
{
    const Config *cfg = ctx->config;
    const Counters *m = &ctx->metrics;
    return bytes_printf(buffer,
        "{\n"
        "  \"version\": \"%s\",\n  \"algorithm\": \"%s\",\n  \"format\": \"%s\",\n"
        "  \"original_elements\": %zu,\n  \"final_elements\": %zu,\n"
        "  \"original_bytes\": %zu,\n  \"final_bytes\": %zu,\n"
        "  \"element_reduction_pct\": %.6f,\n  \"byte_reduction_pct\": %.6f,\n"
        "  \"evaluations\": %" PRIu64 ",\n  \"executions\": %" PRIu64 ",\n  \"target_executions\": %" PRIu64 ",\n"
        "  \"cache_lookups\": %" PRIu64 ",\n  \"cache_hits\": %" PRIu64 ",\n  \"cache_hit_pct\": %.6f,\n"
        "  \"invalid\": %" PRIu64 ",\n  \"unresolved\": %" PRIu64 ",\n"
        "  \"accepted\": %" PRIu64 ",\n  \"rejected\": %" PRIu64 ",\n"
        "  \"explored_nodes\": %" PRIu64 ",\n  \"pruned_nodes\": %" PRIu64 ",\n"
        "  \"wall_ms\": %.6f,\n  \"target_wall_ms\": %.6f,\n"
        "  \"bugshrink_peak_rss_kib\": %" PRIu64 ",\n  \"target_peak_rss_kib\": %" PRIu64 ",\n"
        "  \"max_tests\": %" PRIu64 ",\n  \"duration_ms\": %" PRIu64 ",\n  \"timeout_ms\": %" PRIu64 ",\n"
        "  \"repeat_tests\": %zu,\n  \"exact_limit\": %zu,\n"
        "  \"structured_edits\": %s,\n  \"global_optimum\": %s,\n"
        "  \"minimality\": \"%s\",\n  \"final_verification\": \"%s\",\n  \"incomplete\": %s\n}\n",
        BS_VERSION, algorithms[cfg->algorithm].name, format_name(cfg->format),
        ctx->original->count, ctx->count, ctx->original->raw->len, ctx->best.len,
        calculate_metrics(ctx->original->count, ctx->count), calculate_metrics(ctx->original->raw->len, ctx->best.len),
        m->evaluations, m->executions, m->targets, m->cache_lookups, m->cache_hits, hit_rate(m),
        m->invalid, m->unresolved, m->accepted, m->rejected, m->nodes, m->pruned,
        milliseconds(elapsed_ns(ctx)), milliseconds(m->target_ns), self_peak_rss(), m->target_rss_kib,
        cfg->max_tests, cfg->duration_ms, cfg->timeout_ms, cfg->repeat_tests, cfg->exact_limit,
        ctx->structured ? "true" : "false", ctx->optimal ? "true" : "false",
        minimality_name(ctx->minimality), ctx->final_attempted ? oracle_name(ctx->final) : "not_run",
        ctx->stopped || ctx->search_cutoff || ctx->final != FAIL ? "true" : "false");
}

bool csv_header(Bytes *buffer, bool benchmark)
{
    if (benchmark && !bytes_printf(buffer, "dataset,trial,")) return false;
    return bytes_printf(buffer,
        "algorithm,format,original_elements,final_elements,original_bytes,final_bytes,element_reduction_pct,byte_reduction_pct,"
        "evaluations,executions,target_executions,cache_lookups,cache_hits,cache_hit_pct,wall_ms,"
        "bugshrink_process_peak_rss_kib,target_peak_rss_kib,minimality,global_optimum,reference_optimum,"
        "absolute_gap,percentage_gap,speedup,final_verification,incomplete,max_tests,max_duration_ms,timeout_ms,repeat_tests,exact_limit,structured_edits\n");
}

bool csv_row(const ReductionContext *ctx, Bytes *buffer, const char *dataset, unsigned trial,
             size_t optimum, double speedup, bool benchmark)
{
    const Config *cfg = ctx->config;
    const Counters *m = &ctx->metrics;
    if (benchmark && !bytes_printf(buffer, "%s,%u,", dataset, trial)) return false;
    bool ok = bytes_printf(buffer,
        "%s,%s,%zu,%zu,%zu,%zu,%.6f,%.6f,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
        ",%" PRIu64 ",%.6f,%.6f,%" PRIu64 ",%" PRIu64 ",%s,%s,",
        algorithms[cfg->algorithm].name, format_name(cfg->format), ctx->original->count, ctx->count,
        ctx->original->raw->len, ctx->best.len, calculate_metrics(ctx->original->count, ctx->count),
        calculate_metrics(ctx->original->raw->len, ctx->best.len), m->evaluations, m->executions,
        m->targets, m->cache_lookups, m->cache_hits, hit_rate(m), milliseconds(ctx->elapsed_before_ns),
        self_peak_rss(), m->target_rss_kib, minimality_name(ctx->minimality), ctx->optimal ? "yes" : "no");
    if (!ok) return false;
    if (optimum != SIZE_MAX && !ctx->structured && ctx->final == FAIL && ctx->count >= optimum) {
        size_t gap = ctx->count - optimum;
        if (!bytes_printf(buffer, "%zu,%zu,", optimum, gap)) return false;
        if (optimum && !bytes_printf(buffer, "%.6f", (double)gap * 100.0 / (double)optimum)) return false;
        if (!bytes_printf(buffer, ",")) return false;
    } else if (!bytes_printf(buffer, ",,,")) return false;
    if (speedup >= 0 && !bytes_printf(buffer, "%.6f", speedup)) return false;
    return bytes_printf(buffer, ",%s,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%zu,%zu,%s\n",
                        ctx->final_attempted ? oracle_name(ctx->final) : "not_run",
                        ctx->stopped || ctx->search_cutoff || ctx->final != FAIL ? "yes" : "no",
                        cfg->max_tests, cfg->duration_ms, cfg->timeout_ms, cfg->repeat_tests, cfg->exact_limit,
                        ctx->structured ? "yes" : "no");
}
