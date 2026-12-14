#ifndef BUGSHRINK_H
#define BUGSHRINK_H

#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define BS_VERSION "1.0.0"

typedef struct { unsigned char *data; size_t len, cap; } Bytes;
typedef struct { void *data; size_t len, cap, width; } Vector;
typedef struct { unsigned char *data; size_t size; } Bitset;
typedef struct { size_t start, end; } Span;

typedef enum { TEXT, CSV, JSON } Format;
typedef enum { PASS, FAIL, UNRESOLVED } OracleResult;
typedef enum { EXITED, SIGNALED, TIMED_OUT, LAUNCH_ERROR, INTERRUPTED, RUN_ERROR } RunKind;
typedef enum { EXHAUSTIVE, GREEDY, ITERATIVE, DDMIN, BACKTRACK, BOUND, HIERARCHICAL, ADAPTIVE, ALGORITHM_COUNT } Algorithm;
typedef enum { MIN_UNCHECKED, MIN_VERIFIED, MIN_REDUCIBLE, MIN_INCONCLUSIVE } Minimality;
typedef enum { TONE_RESET, TONE_ACTIVE, TONE_SUCCESS, TONE_INFO } ConsoleTone;

typedef enum { OBJECT, ARRAY, STRING, NUMBER, TRUE_VALUE, FALSE_VALUE, NULL_VALUE } NodeKind;
typedef struct Node {
    NodeKind kind;
    Span token, key;
    struct Node *parent;
    struct Node **children;
    size_t count, capacity, id;
} Node;

typedef struct {
    const Bytes *raw;
    Format format;
    Vector records;
    size_t columns, count;
    Node *root;
} Input;

typedef struct {
    RunKind kind;
    int code;
    Bytes out, err;
    bool out_cut, err_cut, deadline_limited;
    uint64_t wall_ns, rss_kib;
} ProcessResult;

typedef struct {
    Format format;
    Algorithm algorithm;
    const char *input, *output, *report, *checkpoint, *custom, *algorithms;
    const char *expect_stdout, *expect_stderr, *keep_json_key;
    char **target;
    size_t target_count, exact_limit, repeat_tests, capture_limit;
    uint64_t timeout_ms, max_tests, duration_ms, memory_mib, cpu_sec;
    int expect_exit, expect_signal;
    bool expect_timeout, no_cache, verify_minimality, verbose, quiet, no_color, force;
} Config;

typedef struct CacheEntry CacheEntry;
typedef struct { CacheEntry **buckets; size_t cap, count, bytes; } Cache;
typedef struct {
    uint64_t evaluations, executions, targets, cache_lookups, cache_hits;
    uint64_t invalid, unresolved, accepted, rejected, nodes, pruned, target_ns, target_rss_kib;
} Counters;

typedef struct {
    const Config *config;
    const Input *original;
    Bytes best;
    Bitset retained;
    size_t count;
    bool structured, optimal, stopped, error, checkpoint_owned, search_cutoff;
    char *workspace;
    Cache cache;
    Counters metrics;
    uint64_t started_ns, elapsed_before_ns;
    OracleResult final;
    Minimality minimality;
    bool final_attempted, baseline_verified;
    size_t smallest_unknown;
} ReductionContext;

typedef struct {
    const char *name, *path, *description;
    int (*run)(ReductionContext *);
    bool exact;
} ReductionAlgorithm;
extern const ReductionAlgorithm algorithms[ALGORITHM_COUNT];
extern volatile sig_atomic_t cancelled;

bool vec_reserve(Vector *, size_t);
bool vec_push(Vector *, const void *);
bool vec_insert(Vector *, size_t, const void *);
void vec_remove(Vector *, size_t);
void *vec_at(const Vector *, size_t);
void vec_free(Vector *);
bool bytes_add(Bytes *, const void *, size_t);
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
bool bytes_printf(Bytes *, const char *, ...);
bool bytes_copy(Bytes *, const Bytes *);
void bytes_free(Bytes *);
bool read_bytes(const char *, Bytes *);
bool write_bytes(const char *, const Bytes *);
bool atomic_output(const char *, const Bytes *, bool);
bool paths_alias(const char *, const char *);
uint64_t monotonic_ns(void);
uint64_t elapsed_ns(const ReductionContext *);
uint64_t remaining_tests(const ReductionContext *, bool);
uint64_t remaining_ns(const ReductionContext *);

bool bit_init(Bitset *, size_t, bool);
bool bit_copy(Bitset *, const Bitset *);
bool bit_equal(const Bitset *, const Bitset *);
bool bit_get(const Bitset *, size_t);
void bit_set(Bitset *, size_t, bool);
size_t bit_count(const Bitset *);
void bit_free(Bitset *);

uint64_t hash_bytes(const Bytes *);
bool cache_get(const Cache *, const Bytes *, uint64_t, OracleResult *);
void cache_put(Cache *, const Bytes *, uint64_t, OracleResult);
void cache_free(Cache *);

Node *tree_node(NodeKind, Node *, size_t);
bool tree_add(Node *, Node *);
void tree_free(Node *);
Node *parse_json(const Bytes *);
bool emit_json(const Bytes *, const Node *, size_t, const char *, const Bitset *, Bytes *);
bool json_key_equal(const Bytes *, Span, const char *);
bool json_kept_key(const Input *, const char *);
bool parse_text(Input *);
bool parse_csv(Input *);
bool csv_fields(const Bytes *, Span, Vector *);
const char *format_name(Format);
bool input_parse(Input *, const Bytes *, Format);
void input_free(Input *);
bool render_subset(const Input *, const Bitset *, Bytes *);

ProcessResult run_process(char *const *, uint64_t, uint64_t, const Config *);
void process_free(ProcessResult *);
OracleResult classify(const Config *, const ProcessResult *);
OracleResult run_oracle(ReductionContext *, const char *, const Bytes *);
OracleResult evaluate_candidate(ReductionContext *, const Bytes *, bool, bool, bool);
OracleResult evaluate_subset(ReductionContext *, const Bitset *, size_t, bool);
void accept_structured(ReductionContext *, Bytes *, size_t);
bool context_init(ReductionContext *, const Config *, const Input *);
void context_free(ReductionContext *);
int reduction_run(ReductionContext *, bool);
void verify_minimality(ReductionContext *);

bool checkpoint_save(ReductionContext *);
bool checkpoint_load(const char *, Config *, ReductionContext *, Bytes *);
void checkpoint_config_free(Config *);

int reduce_exhaustive(ReductionContext *);
int reduce_greedy(ReductionContext *);
int reduce_iterative_greedy(ReductionContext *);
int reduce_ddmin(ReductionContext *);
int reduce_backtracking(ReductionContext *);
int reduce_branch_and_bound(ReductionContext *);
int reduce_hierarchical(ReductionContext *);
int reduce_adaptive(ReductionContext *);
size_t lower_bound(size_t);
bool partition(const Bitset *, size_t, size_t, bool, Bitset *);
bool ddmin_step(ReductionContext *, size_t);
bool exact_ready(ReductionContext *);
void exact_finish(ReductionContext *);
Algorithm choose_strategy(const ReductionContext *, unsigned, double, unsigned, const char **);

const char *console_color(FILE *, const Config *, ConsoleTone);
void print_summary(const ReductionContext *, const char *, const char *);
bool json_report(const ReductionContext *, Bytes *);
bool csv_header(Bytes *, bool);
bool csv_row(const ReductionContext *, Bytes *, const char *, unsigned, size_t, double, bool);
double calculate_metrics(size_t, size_t);
const char *oracle_name(OracleResult);
const char *minimality_name(Minimality);

#endif
