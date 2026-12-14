#include "benchmark.h"
#include "cli/cli.h"

#include <string.h>
#include <time.h>

static bool text_match(const Input *input, const char *predicate)
{
    bool a = false, b = false, c = false, n = false, wait = false;
    for (size_t i = 0; i < input->records.len; ++i) {
        const Span *row = vec_at(&input->records, i);
        const unsigned char *p = input->raw->data + row->start;
        size_t length = row->end - row->start;
        if (length && p[length - 1] == '\n') --length;
        if (length == 1) {
            a |= *p == 'A';
            b |= *p == 'B';
            c |= *p == 'C';
            n |= *p == 'N';
        } else if (length == 4 && !memcmp(p, "WAIT", 4)) wait = true;
    }
    if (!strcmp(predicate, "single")) return a;
    if (!strcmp(predicate, "interacting")) return b && c;
    if (!strcmp(predicate, "alternate")) return a || (b && c);
    if (!strcmp(predicate, "nonmonotonic")) return (a && !n) || (b && c);
    if (!strcmp(predicate, "timeout") && wait) {
        struct timespec delay = {2, 0};
        (void)nanosleep(&delay, NULL);
    }
    return false;
}

static bool csv_match(const Input *input)
{
    for (size_t i = 1; i < input->records.len; ++i) {
        const Span *span = vec_at(&input->records, i);
        Vector fields = {.width = sizeof(Span)};
        bool match = false;
        if (csv_fields(input->raw, *span, &fields) && fields.len == 2) {
            const Span *field = vec_at(&fields, 1);
            match = field->end - field->start == 3 && !memcmp(input->raw->data + field->start, "BAD", 3);
        }
        vec_free(&fields);
        if (match) return true;
    }
    return false;
}

static bool json_match(const Input *input)
{
    if (input->root->kind != OBJECT) return false;
    for (size_t i = 0; i < input->root->count; ++i) {
        const Node *outer = input->root->children[i];
        if (outer->kind != OBJECT || !json_key_equal(input->raw, outer->key, "outer")) continue;
        for (size_t j = 0; j < outer->count; ++j) {
            const Node *child = outer->children[j];
            if (child->kind == TRUE_VALUE && json_key_equal(input->raw, child->key, "trigger")) return true;
        }
    }
    return false;
}

int benchmark_target(const char *predicate, const char *path)
{
    Bytes bytes = {0};
    Format format = !strcmp(predicate, "csv") ? CSV : (!strcmp(predicate, "json") ? JSON : TEXT);
    Input input = {0};
    bool ok = read_bytes(path, &bytes) && input_parse(&input, &bytes, format);
    bool match = ok && (format == TEXT ? text_match(&input, predicate) :
                       (format == CSV ? csv_match(&input) : json_match(&input)));
    input_free(&input);
    bytes_free(&bytes);
    return ok ? (match ? 1 : 0) : 2;
}

int benchmark_command(const Arguments *args)
{
    static const Dataset datasets[] = {
        {"alternative-10", "alternate", TEXT, 10}, {"nonmonotonic-10", "nonmonotonic", TEXT, 10},
        {"single-100", "single", TEXT, 100}, {"interacting-1000", "interacting", TEXT, 1000},
        {"single-10000", "single", TEXT, 10000}, {"csv-100", "csv", CSV, 100},
        {"nested-json", "json", JSON, 0}, {"timeout-10", "timeout", TEXT, 10}
    };
    const Algorithm small[] = {GREEDY, ITERATIVE, DDMIN, EXHAUSTIVE, BACKTRACK, BOUND, ADAPTIVE};
    const Algorithm large[] = {GREEDY, DDMIN, ADAPTIVE};
    const Algorithm structured[] = {GREEDY, DDMIN, HIERARCHICAL, ADAPTIVE};
    const Algorithm timeout[] = {DDMIN, ADAPTIVE};
    Config cfg = args->cfg;
    if (!cfg.report) cfg.report = "bugshrink-benchmark.csv";
    if (!protect_destinations(&cfg, false, false, false)) return 2;
    Bytes table = {0};
    if (!csv_header(&table, true)) { bytes_free(&table); return 4; }
    int result = 0;
    size_t datasets_to_run = args->quick ? 1u : sizeof(datasets) / sizeof(datasets[0]);
    for (size_t i = 0; i < datasets_to_run && !cancelled; ++i) {
        const Dataset *data = &datasets[i];
        Bytes raw = {0};
        Input input = {0};
        if (!build_dataset(data, &raw) || !input_parse(&input, &raw, data->format)) {
            input_free(&input);
            bytes_free(&raw);
            result = 4;
            break;
        }
        char *target[] = {"/proc/self/exe", "__benchmark-target", (char *)data->predicate, "{input}", NULL};
        cfg.target = target;
        cfg.target_count = 4;
        cfg.format = data->format;
        cfg.expect_timeout = !strcmp(data->predicate, "timeout");
        cfg.expect_exit = cfg.expect_timeout ? -1 : 1;
        cfg.timeout_ms = cfg.expect_timeout ? 25u : 1000u;
        cfg.max_tests = args->tests_given ? args->cfg.max_tests : (i < 2 ? 1200u : 128u);
        const Algorithm *methods = i < 2 ? small : large;
        size_t method_count = i < 2 ? sizeof(small) / sizeof(*small) : sizeof(large) / sizeof(*large);
        if (data->format != TEXT) { methods = structured; method_count = sizeof(structured) / sizeof(*structured); }
        if (cfg.expect_timeout) { methods = timeout; method_count = sizeof(timeout) / sizeof(*timeout); }
        if (!args->cfg.quiet) printf("Benchmark %s (%u trials, max %llu launches per algorithm)\n",
                                    data->name, args->trials, (unsigned long long)cfg.max_tests);
        cfg.quiet = true;
        for (unsigned trial = 1; trial <= args->trials && !cancelled; ++trial) {
            result = comparison(&cfg, &input, methods, method_count, &table, data->name, trial);
            if (result != 0 && result != 5) break;
        }
        input_free(&input);
        bytes_free(&raw);
        if (result != 0 && result != 5) break;
    }
    if ((result == 0 || result == 5) && !atomic_output(cfg.report, &table, cfg.force)) {
        perror(cfg.report);
        result = 4;
    } else if ((result == 0 || result == 5) && !args->cfg.quiet) printf("Benchmark report %s\n", cfg.report);
    bytes_free(&table);
    if (cancelled) return 5;
    return result == 5 ? 0 : result; /* Individual budget-limited runs are valid measurements. */
}
