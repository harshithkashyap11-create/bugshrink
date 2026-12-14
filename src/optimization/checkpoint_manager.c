#include "bugshrink/bugshrink.h"

#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char version[] = "BUGSHRINK-CHECKPOINT 1\n";

static bool emit_number(Bytes *out, uint64_t value)
{
    return bytes_printf(out, "%" PRIu64 "\n", value);
}

static bool emit_blob(Bytes *out, const void *data, size_t len)
{
    static const char digits[] = "0123456789abcdef";
    if (!data) return bytes_add(out, "-\n", 2);
    if (len > SIZE_MAX / 2 || len * 2 > SIZE_MAX - out->len - 1) return false;
    Vector buffer = {out->data, out->len, out->cap, 1};
    if (!vec_reserve(&buffer, out->len + len * 2 + 1)) return false;
    out->data = buffer.data;
    out->cap = buffer.cap;
    const unsigned char *bytes = data;
    for (size_t i = 0; i < len; ++i) {
        out->data[out->len++] = (unsigned char)digits[bytes[i] >> 4];
        out->data[out->len++] = (unsigned char)digits[bytes[i] & 15u];
    }
    return bytes_add(out, "\n", 1);
}

static bool emit_string(Bytes *out, const char *data)
{
    return emit_blob(out, data, data ? strlen(data) : 0);
}

static uint64_t flags(const Config *cfg)
{
    return (uint64_t)cfg->expect_timeout | ((uint64_t)cfg->no_cache << 1) |
           ((uint64_t)cfg->verify_minimality << 2) | ((uint64_t)cfg->verbose << 3) |
           ((uint64_t)cfg->quiet << 4) | ((uint64_t)cfg->no_color << 5);
}

bool checkpoint_save(ReductionContext *ctx)
{
    const Config *cfg = ctx->config;
    const Counters *m = &ctx->metrics;
    Bytes out = {0};
    char *cwd = getcwd(NULL, 0);
    uint64_t numbers[] = {
        cfg->format, cfg->algorithm, cfg->exact_limit, cfg->repeat_tests, cfg->capture_limit,
        cfg->timeout_ms, cfg->max_tests, cfg->duration_ms, cfg->memory_mib, cfg->cpu_sec,
        (uint64_t)(cfg->expect_exit + 1), (uint64_t)cfg->expect_signal, flags(cfg), cfg->target_count,
        ctx->retained.size, ctx->count, ctx->structured, elapsed_ns(ctx),
        m->evaluations, m->executions, m->targets, m->cache_lookups, m->cache_hits, m->invalid,
        m->unresolved, m->accepted, m->rejected, m->nodes, m->pruned, m->target_ns, m->target_rss_kib
    };
    bool ok = cwd && bytes_add(&out, version, sizeof(version) - 1);
    for (size_t i = 0; ok && i < sizeof(numbers) / sizeof(numbers[0]); ++i)
        ok = emit_number(&out, numbers[i]);
    const char *strings[] = {cwd, cfg->input, cfg->output, cfg->report, cfg->custom,
                            cfg->expect_stdout, cfg->expect_stderr, cfg->keep_json_key};
    for (size_t i = 0; ok && i < sizeof(strings) / sizeof(strings[0]); ++i)
        ok = emit_string(&out, strings[i]);
    for (size_t i = 0; ok && i < cfg->target_count; ++i) ok = emit_string(&out, cfg->target[i]);
    size_t bytes = ctx->retained.size / 8 + (ctx->retained.size % 8 != 0);
    if (ok) ok = emit_blob(&out, ctx->retained.data, bytes) &&
                 emit_blob(&out, ctx->original->raw->data, ctx->original->raw->len) &&
                 emit_blob(&out, ctx->best.data, ctx->best.len);
    if (ok) ok = atomic_output(cfg->checkpoint, &out, ctx->checkpoint_owned || cfg->force);
    if (ok) ctx->checkpoint_owned = true;
    free(cwd);
    bytes_free(&out);
    return ok;
}

typedef struct { const Bytes *bytes; size_t at; } Reader;

static bool line(Reader *reader, Span *span)
{
    if (reader->at == reader->bytes->len) return false;
    size_t start = reader->at;
    while (reader->at < reader->bytes->len && reader->bytes->data[reader->at] != '\n') ++reader->at;
    if (reader->at == reader->bytes->len) return false;
    *span = (Span){start, reader->at++};
    return true;
}

static bool read_number(Reader *reader, uint64_t *value)
{
    Span field;
    if (!line(reader, &field) || field.start == field.end) return false;
    *value = 0;
    for (size_t i = field.start; i < field.end; ++i) {
        unsigned char c = reader->bytes->data[i];
        if (c < '0' || c > '9' || *value > (UINT64_MAX - (c - '0')) / 10) return false;
        *value = *value * 10 + (c - '0');
    }
    return true;
}

static int digit(unsigned char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool read_blob(Reader *reader, Bytes *out)
{
    Span field;
    if (!line(reader, &field)) return false;
    const unsigned char *data = reader->bytes->data;
    if (field.end - field.start == 1 && data[field.start] == '-') return true;
    if ((field.end - field.start) % 2 || !bytes_add(out, NULL, 0)) return false;
    for (size_t i = field.start; i < field.end; i += 2) {
        int high = digit(data[i]), low = digit(data[i + 1]);
        if (high < 0 || low < 0) return false;
        unsigned char byte = (unsigned char)(high * 16 + low);
        if (!bytes_add(out, &byte, 1)) return false;
    }
    return true;
}

static bool read_string(Reader *reader, const char **text)
{
    Bytes value = {0};
    if (!read_blob(reader, &value) || (value.len && memchr(value.data, 0, value.len))) {
        bytes_free(&value);
        return false;
    }
    *text = (const char *)value.data;
    return true;
}

static bool read_state(Reader *reader, Config *cfg, ReductionContext *saved, Bytes *original)
{
    uint64_t values[31];
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (!read_number(reader, &values[i])) return false;
    if (values[0] > JSON || values[1] >= ALGORITHM_COUNT || values[2] > 64 ||
        values[3] > 1000 || values[4] > SIZE_MAX || values[10] > 256 || values[11] > 64 ||
        values[12] > 63 || values[13] == 0 || values[13] > 65536 ||
        values[14] > SIZE_MAX || values[15] > values[14] || values[16] > 1)
        return false;
    *cfg = (Config){
        .format = (Format)values[0], .algorithm = (Algorithm)values[1], .exact_limit = (size_t)values[2],
        .repeat_tests = (size_t)values[3], .capture_limit = (size_t)values[4],
        .timeout_ms = values[5], .max_tests = values[6], .duration_ms = values[7],
        .memory_mib = values[8], .cpu_sec = values[9], .expect_exit = (int)values[10] - 1,
        .expect_signal = (int)values[11], .expect_timeout = (values[12] & 1) != 0,
        .no_cache = (values[12] & 2) != 0, .verify_minimality = (values[12] & 4) != 0,
        .verbose = (values[12] & 8) != 0, .quiet = (values[12] & 16) != 0,
        .no_color = (values[12] & 32) != 0, .target_count = (size_t)values[13]
    };
    saved->count = (size_t)values[15];
    saved->structured = values[16] != 0;
    saved->elapsed_before_ns = values[17];
    saved->metrics = (Counters){
        values[18], values[19], values[20], values[21], values[22], values[23], values[24],
        values[25], values[26], values[27], values[28], values[29], values[30]
    };
    const char *directory = NULL;
    char *cwd = getcwd(NULL, 0);
    bool ok = read_string(reader, &directory) && directory && cwd && !strcmp(directory, cwd);
    free((void *)directory);
    free(cwd);
    if (!ok) return false;

    const char **strings[] = {&cfg->input, &cfg->output, &cfg->report, &cfg->custom,
                              &cfg->expect_stdout, &cfg->expect_stderr, &cfg->keep_json_key};
    for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); ++i)
        if (!read_string(reader, strings[i])) return false;
    cfg->target = calloc(cfg->target_count + 1, sizeof(*cfg->target));
    if (!cfg->target) return false;
    for (size_t i = 0; i < cfg->target_count; ++i) {
        const char *argument = NULL;
        if (!read_string(reader, &argument) || !argument) return false;
        cfg->target[i] = (char *)argument;
    }

    Bytes packed = {0};
    size_t bits = (size_t)values[14], expected = bits / 8 + (bits % 8 != 0);
    ok = read_blob(reader, &packed) && packed.data && packed.len == expected &&
         read_blob(reader, original) && original->data &&
         read_blob(reader, &saved->best) && saved->best.data;
    if (ok && bits % 8) ok = (packed.data[expected - 1] >> (bits % 8)) == 0;
    if (ok) {
        saved->retained = (Bitset){packed.data, bits};
        packed = (Bytes){0};
    }
    bytes_free(&packed);
    return ok;
}

bool checkpoint_load(const char *path, Config *cfg, ReductionContext *saved, Bytes *original)
{
    Bytes contents = {0};
    bool ok = read_bytes(path, &contents) && contents.len >= sizeof(version) - 1 &&
              !memcmp(contents.data, version, sizeof(version) - 1);
    Reader reader = {&contents, sizeof(version) - 1};
    if (ok) ok = read_state(&reader, cfg, saved, original) && reader.at == contents.len;
    bytes_free(&contents);
    if (ok) {
        cfg->checkpoint = path;
        saved->checkpoint_owned = true;
    }
    return ok;
}

void checkpoint_config_free(Config *cfg)
{
    const char *strings[] = {cfg->input, cfg->output, cfg->report, cfg->custom,
                            cfg->expect_stdout, cfg->expect_stderr, cfg->keep_json_key};
    for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); ++i) free((void *)strings[i]);
    if (cfg->target) for (size_t i = 0; i < cfg->target_count; ++i) free(cfg->target[i]);
    free(cfg->target);
}
