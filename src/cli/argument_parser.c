#include "cli.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define MAX_NS_MS (UINT64_MAX / UINT64_C(1000000))

Config default_config(void)
{
    return (Config){.format = TEXT, .algorithm = DDMIN, .exact_limit = 20,
                    .repeat_tests = 1, .capture_limit = 1024u * 1024u, .timeout_ms = 1000,
                    .expect_exit = -1};
}

static bool numeric(const char *value, uint64_t max, uint64_t *out)
{
    if (!value || !*value) return false;
    uint64_t result = 0;
    for (const unsigned char *c = (const unsigned char *)value; *c; ++c) {
        if (*c < '0' || *c > '9') return false;
        uint64_t digit = *c - '0';
        if (digit > max || result > (max - digit) / 10) return false;
        result = result * 10 + digit;
    }
    *out = result;
    return true;
}

static bool option(Arguments *args, const char *name, const char *value)
{
    Config *c = &args->cfg;
    uint64_t number;
    if (!strcmp(name, "--format")) {
        args->format_given = true;
        for (int f = TEXT; f <= JSON; ++f) {
            if (!strcmp(value, format_name((Format)f))) { c->format = (Format)f; return true; }
        }
        return false;
    }
    if (!strcmp(name, "--algorithm")) {
        args->algorithm_given = true;
        if (!strcmp(value, "branch-and-bound")) { c->algorithm = BOUND; return true; }
        for (int i = 0; i < ALGORITHM_COUNT; ++i) {
            if (!strcmp(value, algorithms[i].name)) { c->algorithm = (Algorithm)i; return true; }
        }
        return false;
    }
    if (!strcmp(name, "--algorithms")) c->algorithms = value;
    else if (!strcmp(name, "--output")) c->output = value;
    else if (!strcmp(name, "--report")) c->report = value;
    else if (!strcmp(name, "--checkpoint")) c->checkpoint = value;
    else if (!strcmp(name, "--oracle")) c->custom = value;
    else if (!strcmp(name, "--expect-stdout")) c->expect_stdout = value;
    else if (!strcmp(name, "--expect-stderr")) c->expect_stderr = value;
    else if (!strcmp(name, "--keep-json-key")) c->keep_json_key = value;
    else if (!strcmp(name, "--expect-exit") && numeric(value, 255, &number)) c->expect_exit = (int)number;
    else if (!strcmp(name, "--expect-signal") && numeric(value, 64, &number) && number) c->expect_signal = (int)number;
    else if (!strcmp(name, "--timeout-ms") && numeric(value, MAX_NS_MS, &number) && number) c->timeout_ms = number;
    else if (!strcmp(name, "--max-tests") && numeric(value, UINT64_MAX, &number)) {
        c->max_tests = number;
        args->tests_given = true;
    } else if (!strcmp(name, "--max-duration-sec") && numeric(value, MAX_NS_MS / 1000u, &number)) {
        c->duration_ms = number * 1000u;
        args->duration_given = true;
    } else if (!strcmp(name, "--exact-limit") && numeric(value, 64, &number)) c->exact_limit = (size_t)number;
    else if (!strcmp(name, "--repeat-tests") && numeric(value, 1000, &number) && number) c->repeat_tests = (size_t)number;
    else if (!strcmp(name, "--capture-limit") && numeric(value, SIZE_MAX, &number)) c->capture_limit = (size_t)number;
    else if (!strcmp(name, "--memory-mib") && numeric(value, UINT64_MAX / 1048576u, &number)) c->memory_mib = number;
    else if (!strcmp(name, "--cpu-sec") && numeric(value, UINT64_MAX, &number)) c->cpu_sec = number;
    else if (!strcmp(name, "--trials") && numeric(value, 30, &number) && number) args->trials = (unsigned)number;
    else return false;
    return true;
}

static bool flag(Arguments *args, const char *name)
{
    Config *c = &args->cfg;
    if (!strcmp(name, "--help")) args->show_help = true;
    else if (!strcmp(name, "--expect-timeout")) c->expect_timeout = true;
    else if (!strcmp(name, "--no-cache")) c->no_cache = true;
    else if (!strcmp(name, "--verify-minimality")) c->verify_minimality = true;
    else if (!strcmp(name, "--verbose")) c->verbose = true;
    else if (!strcmp(name, "--quiet")) c->quiet = true;
    else if (!strcmp(name, "--no-color")) c->no_color = true;
    else if (!strcmp(name, "--force")) c->force = true;
    else if (!strcmp(name, "--quick") && args->command == CMD_BENCHMARK) args->quick = true;
    else return false;
    return true;
}

static bool allowed(Command cmd, const char *name)
{
    if (!strcmp(name, "--help") || !strcmp(name, "--quiet") || !strcmp(name, "--no-color")) return true;
    if (cmd == CMD_INSPECT) return !strcmp(name, "--format");
    if (cmd == CMD_RESUME)
        return !strcmp(name, "--max-tests") || !strcmp(name, "--max-duration-sec") ||
               !strcmp(name, "--force") || !strcmp(name, "--verbose") ||
               !strcmp(name, "--report") || !strcmp(name, "--output");
    if (cmd == CMD_BENCHMARK)
        return !strcmp(name, "--trials") || !strcmp(name, "--quick") ||
               !strcmp(name, "--report") || !strcmp(name, "--force") ||
               !strcmp(name, "--max-tests") || !strcmp(name, "--max-duration-sec") ||
               !strcmp(name, "--no-cache") || !strcmp(name, "--verify-minimality");
    if (!strcmp(name, "--trials") || !strcmp(name, "--quick")) return false;
    if (!strcmp(name, "--algorithms")) return cmd == CMD_COMPARE;
    if (!strcmp(name, "--algorithm") || !strcmp(name, "--output") || !strcmp(name, "--checkpoint"))
        return cmd == CMD_REDUCE;
    if (cmd == CMD_VERIFY && (!strcmp(name, "--exact-limit") || !strcmp(name, "--verify-minimality")))
        return false;
    return true;
}

static Format infer_format(const char *path)
{
    const char *extension = strrchr(path, '.');
    if (extension && !strcmp(extension, ".csv")) return CSV;
    if (extension && !strcmp(extension, ".json")) return JSON;
    return TEXT;
}

bool config_check(const Config *cfg)
{
    if (!cfg->input || !*cfg->input || !cfg->target_count || !cfg->target || !*cfg->target[0] ||
        !cfg->timeout_ms || cfg->timeout_ms > MAX_NS_MS || cfg->duration_ms > MAX_NS_MS ||
        !cfg->repeat_tests || cfg->repeat_tests > 1000 || cfg->memory_mib > UINT64_MAX / 1048576u)
        return false;
    unsigned exit_modes = (unsigned)(cfg->expect_exit >= 0) + (unsigned)(cfg->expect_signal > 0) + cfg->expect_timeout;
    if (exit_modes > 1 || (cfg->keep_json_key && cfg->format != JSON) || (cfg->quiet && cfg->verbose)) return false;
    if ((cfg->output && !*cfg->output) || (cfg->report && !*cfg->report) ||
        (cfg->checkpoint && !*cfg->checkpoint) || (cfg->custom && !*cfg->custom) ||
        (cfg->expect_stdout && !*cfg->expect_stdout) || (cfg->expect_stderr && !*cfg->expect_stderr))
        return false;
    for (size_t i = 1; i < cfg->target_count; ++i)
        if (!strcmp(cfg->target[i], "{input}")) return true;
    return false;
}

bool parse_args(Arguments *args, int argc, char **argv)
{
    static const char *commands_list[] = {"reduce", "verify", "compare", "benchmark", "inspect", "resume"};
    args->cfg = default_config();
    args->trials = 3;
    if (argc < 2) return false;
    bool found = false;
    for (size_t i = 0; i < sizeof(commands_list) / sizeof(commands_list[0]); ++i) {
        if (!strcmp(argv[1], commands_list[i])) { args->command = (Command)i; found = true; break; }
    }
    if (!found) return false;
    for (int i = 2; i < argc; ++i) {
        const char *word = argv[i];
        if (!strcmp(word, "--")) {
            if (args->command == CMD_RESUME || args->command == CMD_INSPECT || args->command == CMD_BENCHMARK)
                return false;
            args->cfg.target = argv + i + 1;
            args->cfg.target_count = (size_t)(argc - i - 1);
            break;
        }
        if (word[0] != '-') {
            if (args->cfg.input || args->command == CMD_BENCHMARK) return false;
            args->cfg.input = word;
            continue;
        }
        if (!allowed(args->command, word)) {
            fprintf(stderr, "Unsupported option %s for %s\n", word, argv[1]);
            return false;
        }
        if (flag(args, word)) continue;
        if (i + 1 >= argc || !option(args, word, argv[i + 1])) {
            fprintf(stderr, "Invalid option or value for %s\n", word);
            return false;
        }
        ++i;
    }
    if (args->show_help) return true;
    if (args->command == CMD_BENCHMARK) return !args->cfg.report || *args->cfg.report;
    if (!args->cfg.input || !*args->cfg.input) return false;
    if (!args->format_given) args->cfg.format = infer_format(args->cfg.input);
    if (args->command == CMD_INSPECT || args->command == CMD_RESUME) return true;
    Config *cfg = &args->cfg;
    if (cfg->expect_exit < 0 && !cfg->expect_signal && !cfg->expect_timeout &&
        !cfg->custom && !cfg->expect_stdout && !cfg->expect_stderr)
        cfg->expect_exit = 1;
    return config_check(cfg);
}
