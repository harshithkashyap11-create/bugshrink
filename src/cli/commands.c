#include "cli.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static bool same_bytes(const Bytes *a, const Bytes *b)
{
    return a->len == b->len && (!a->len || !memcmp(a->data, b->data, a->len));
}

static bool existing(const char *path)
{
    struct stat file;
    return lstat(path, &file) == 0 || errno != ENOENT;
}

bool protect_destinations(const Config *cfg, bool replace_output, bool replace_report, bool own_checkpoint)
{
    const char *paths[] = {cfg->output, cfg->report, cfg->checkpoint};
    const bool allowed[] = {replace_output || cfg->force, replace_report || cfg->force, own_checkpoint || cfg->force};
    for (size_t i = 0; i < 3; ++i) {
        if (!paths[i]) continue;
        if (paths_alias(paths[i], cfg->input)) {
            fprintf(stderr, "Destination aliases the original input: %s\n", paths[i]);
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if (paths_alias(paths[i], paths[j])) {
                fprintf(stderr, "Destinations alias one another: %s\n", paths[i]);
                return false;
            }
        }
        if (!allowed[i] && existing(paths[i])) {
            fprintf(stderr, "Destination already exists: %s\n", paths[i]);
            return false;
        }
    }
    return true;
}

static int publish(const ReductionContext *ctx, bool replace_output, bool replace_report, int status)
{
    const Config *cfg = ctx->config;
    const char *out = NULL, *report = NULL;
    if (cfg->output && ctx->baseline_verified) {
        if (!atomic_output(cfg->output, &ctx->best, cfg->force || replace_output)) {
            perror(cfg->output);
            return 4;
        }
        out = cfg->output;
    }
    if (cfg->report) {
        Bytes data = {0};
        bool ok = json_report(ctx, &data) && atomic_output(cfg->report, &data, cfg->force || replace_report);
        bytes_free(&data);
        if (!ok) { perror(cfg->report); return 4; }
        report = cfg->report;
    }
    print_summary(ctx, out, report);
    return status;
}

static bool load_input(const Config *cfg, Bytes *raw, Input *input)
{
    if (!read_bytes(cfg->input, raw)) { perror(cfg->input); return false; }
    if (!input_parse(input, raw, cfg->format) || !json_kept_key(input, cfg->keep_json_key)) {
        fprintf(stderr, "Invalid %s input or missing required root key: %s\n", format_name(cfg->format), cfg->input);
        return false;
    }
    return true;
}

static bool parse_algorithms(const char *list, Algorithm *results, size_t *count)
{
    if (!list) list = "greedy,iterative-greedy,ddmin,adaptive";
    const char *start = list;
    *count = 0;
    for (;;) {
        const char *end = strchr(start, ',');
        size_t length = end ? (size_t)(end - start) : strlen(start);
        Algorithm match = ALGORITHM_COUNT;
        for (int i = 0; i < ALGORITHM_COUNT; ++i)
            if (length == strlen(algorithms[i].name) && !memcmp(start, algorithms[i].name, length))
                match = (Algorithm)i;
        if (match == ALGORITHM_COUNT) return false;
        for (size_t i = 0; i < *count; ++i) if (results[i] == match) return false;
        results[(*count)++] = match;
        if (!end) return true;
        start = end + 1;
    }
}

int comparison(const Config *base, const Input *input, const Algorithm *methods, size_t count,
               Bytes *table, const char *dataset, unsigned trial)
{
    ReductionContext snapshots[ALGORITHM_COUNT];
    Config configs[ALGORITHM_COUNT];
    size_t optimum = SIZE_MAX, completed = 0;
    int overall = 0;
    for (size_t i = 0; i < count && !cancelled; ++i) {
        configs[i] = *base;
        configs[i].algorithm = methods[i];
        ReductionContext context;
        if (!context_init(&context, &configs[i], input)) { context_free(&context); return 4; }
        int status = reduction_run(&context, false);
        print_summary(&context, NULL, NULL);
        uint64_t runtime = elapsed_ns(&context);
        if (context.optimal && context.count < optimum) optimum = context.count;
        snapshots[i] = context;
        context_free(&context);
        snapshots[i].elapsed_before_ns = runtime;
        snapshots[i].best.data = NULL;
        ++completed;
        if (status == 3 || status == 4) return status;
        if (status) overall = 5;
    }

    for (size_t i = 0; i < completed; ++i) {
        uint64_t time = snapshots[i].elapsed_before_ns;
        double speedup = time && snapshots[0].final == FAIL && snapshots[i].final == FAIL ?
                         (double)snapshots[0].elapsed_before_ns / (double)time : -1.0;
        if (!csv_row(&snapshots[i], table, dataset, trial, optimum, speedup, dataset != NULL)) return 4;
    }
    return cancelled ? 5 : overall;
}

static int run_known(Arguments *args)
{
    Config *cfg = &args->cfg;
    Bytes raw = {0};
    Input input = {0};
    int result = 2;
    if (args->command == CMD_REDUCE && !cfg->output) {
        static const char *defaults[] = {"bugshrink-reduced.txt", "bugshrink-reduced.csv", "bugshrink-reduced.json"};
        cfg->output = defaults[cfg->format];
    }
    if (!protect_destinations(cfg, false, false, false) || !load_input(cfg, &raw, &input)) goto cleanup;
    if (args->command == CMD_INSPECT) {
        if (!cfg->quiet) {
            printf("Format %s\nBytes %zu\nRemovable elements %zu\n",
                   format_name(input.format), raw.len, input.count);
            if (input.format == CSV)
                printf("Columns %zu\nProtected header %s\n", input.columns, input.records.len ? "yes" : "no");
        }
        result = 0;
    } else if (args->command == CMD_COMPARE) {
        Algorithm methods[ALGORITHM_COUNT];
        size_t count = 0;
        if (!parse_algorithms(cfg->algorithms, methods, &count)) {
            fprintf(stderr, "Expected a comma-separated list of distinct algorithm names\n");
            goto cleanup;
        }
        Bytes table = {0};
        result = csv_header(&table, false) ? comparison(cfg, &input, methods, count, &table, NULL, 0) : 4;
        if (result == 0 || result == 5) {
            if (cfg->report) {
                if (!atomic_output(cfg->report, &table, cfg->force)) { perror(cfg->report); result = 4; }
            } else if (!cfg->quiet && fwrite(table.data, 1, table.len, stdout) != table.len) result = 4;
        }
        bytes_free(&table);
    } else {
        ReductionContext context;
        if (!context_init(&context, cfg, &input)) {
            perror("initializing evaluator");
            context_free(&context);
            result = 4;
            goto cleanup;
        }
        if (args->command == CMD_VERIFY) {
            context.final_attempted = true;
            context.final = evaluate_candidate(&context, &raw, true, false, false);
            result = context.error ? 4 : (context.final == FAIL ? 0 : (context.stopped ? 5 : 3));
        } else result = reduction_run(&context, false);
        result = publish(&context, false, false, result);
        context_free(&context);
    }

cleanup:
    input_free(&input);
    bytes_free(&raw);
    return result;
}

static bool same_saved_file(const char *path, const Bytes *expected)
{
    if (!path) return false;
    Bytes current = {0};
    bool same = read_bytes(path, &current) && same_bytes(&current, expected);
    bytes_free(&current);
    return same;
}


static int resume(const Arguments *args)
{
    Config cfg = {0};
    ReductionContext saved = {0};
    Bytes saved_input = {0}, current = {0}, rendered = {0};
    Input original = {0}, candidate = {0};
    int result = 2;
    if (!checkpoint_load(args->cfg.input, &cfg, &saved, &saved_input)) {
        fprintf(stderr, "Unreadable or incompatible checkpoint: %s\n", args->cfg.input);
        goto cleanup;
    }
    if (args->tests_given) cfg.max_tests = args->cfg.max_tests;
    if (args->duration_given) cfg.duration_ms = args->cfg.duration_ms;
    if (args->cfg.output) {
        char *destination = strdup(args->cfg.output);
        if (!destination) { result = 4; goto cleanup; }
        free((void *)cfg.output);
        cfg.output = destination;
    }
    if (args->cfg.report) {
        char *destination = strdup(args->cfg.report);
        if (!destination) { result = 4; goto cleanup; }
        free((void *)cfg.report);
        cfg.report = destination;
    }
    if (args->cfg.quiet) { cfg.quiet = true; cfg.verbose = false; }
    if (args->cfg.verbose) { cfg.verbose = true; cfg.quiet = false; }
    if (args->cfg.no_color) cfg.no_color = true;
    cfg.force = args->cfg.force;
    if (!config_check(&cfg) || !load_input(&cfg, &current, &original) || !same_bytes(&current, &saved_input) ||
        original.count != saved.retained.size ||
        !input_parse(&candidate, &saved.best, cfg.format) || candidate.count != saved.count ||
        (saved.structured && cfg.format == TEXT) ||
        (!saved.structured && (!render_subset(&original, &saved.retained, &rendered) ||
                                !same_bytes(&rendered, &saved.best)))) {
        fprintf(stderr, "Checkpoint state and current original input do not match\n");
        goto cleanup;
    }
    bool own_output = !args->cfg.output && same_saved_file(cfg.output, &saved.best);
    bool own_report = false;
    if (!protect_destinations(&cfg, own_output, own_report, true)) goto cleanup;

    ReductionContext ctx;
    if (!context_init(&ctx, &cfg, &original)) { context_free(&ctx); result = 4; goto cleanup; }
    if (!bytes_copy(&ctx.best, &saved.best) || !bit_copy(&ctx.retained, &saved.retained)) {
        context_free(&ctx);
        result = 4;
        goto cleanup;
    }
    ctx.structured = saved.structured;
    ctx.count = saved.count;
    ctx.metrics = saved.metrics;
    ctx.elapsed_before_ns = saved.elapsed_before_ns;
    ctx.checkpoint_owned = true;
    result = reduction_run(&ctx, true);
    result = publish(&ctx, own_output && same_saved_file(cfg.output, &saved.best), own_report, result);
    context_free(&ctx);

cleanup:
    input_free(&candidate);
    input_free(&original);
    bytes_free(&saved_input);
    bytes_free(&current);
    bytes_free(&rendered);
    context_free(&saved);
    checkpoint_config_free(&cfg);
    return result;
}

int commands(int argc, char **argv)
{
    if (argc == 1 || (argc == 2 && (!strcmp(argv[1], "help") || !strcmp(argv[1], "--help")))) {
        help();
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "version") || !strcmp(argv[1], "--version"))) {
        puts("BugShrink " BS_VERSION);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "algorithms")) {
        for (size_t i = 0; i < ALGORITHM_COUNT; ++i)
            printf("%-17s %s\n                  %s\n", algorithms[i].name,
                   algorithms[i].description, algorithms[i].path);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "__benchmark-target")) return benchmark_target(argv[2], argv[3]);
    Arguments args = {0};
    if (!parse_args(&args, argc, argv)) {
        fprintf(stderr, "Invalid command, options, or missing '{input}' target argument. See bugshrink --help.\n");
        return 2;
    }
    if (args.show_help) { help(); return 0; }
    if (args.command == CMD_RESUME) return resume(&args);
    if (args.command == CMD_BENCHMARK) return benchmark_command(&args);
    return run_known(&args);
}
