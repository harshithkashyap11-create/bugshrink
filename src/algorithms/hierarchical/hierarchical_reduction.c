#include "bugshrink/bugshrink.h"

#include <string.h>

static bool try_edit(ReductionContext *ctx, Bytes *candidate, size_t count)
{
    if (count > ctx->count || (count == ctx->count && candidate->len >= ctx->best.len)) return false;
    if (evaluate_candidate(ctx, candidate, false, true, false) != FAIL) {
        ++ctx->metrics.rejected;
        return false;
    }
    accept_structured(ctx, candidate, count);
    return true;
}

static bool csv_edit(ReductionContext *ctx, const Input *input)
{
    for (size_t row = 1; row < input->records.len && !ctx->stopped && !ctx->error; ++row) {
        const Span *record = vec_at(&input->records, row);
        Vector fields = {.width = sizeof(Span)};
        if (!csv_fields(input->raw, *record, &fields)) ctx->error = true;
        for (size_t i = 0; i < fields.len && !ctx->stopped && !ctx->error; ++i) {
            Span field = *(const Span *)vec_at(&fields, i);
            if (field.start == field.end) continue;
            /* An unterminated one-column empty row would vanish from the file. */
            const char *replacement = input->columns == 1 && field.end == input->raw->len ? "\"\"" : "";
            if (field.end - field.start <= strlen(replacement)) continue;
            Bytes output = {0};
            bool written = bytes_add(&output, input->raw->data, field.start) &&
                           bytes_add(&output, replacement, strlen(replacement)) &&
                           bytes_add(&output, input->raw->data + field.end, input->raw->len - field.end);
            if (!written) ctx->error = true;
            bool progress = written && try_edit(ctx, &output, input->count);
            bytes_free(&output);
            if (progress) { vec_free(&fields); return true; }
        }
        vec_free(&fields);
    }
    return false;
}

static bool csv_delete_row(ReductionContext *ctx, const Input *input)
{
    Bitset keep = {0};
    if (!bit_init(&keep, input->count, true)) { ctx->error = true; return false; }
    bool progress = false;
    for (size_t i = 0; i < input->count && !progress && !ctx->stopped && !ctx->error; ++i) {
        Bytes output = {0};
        bit_set(&keep, i, false);
        if (!render_subset(input, &keep, &output)) ctx->error = true;
        else progress = try_edit(ctx, &output, input->count - 1);
        bit_set(&keep, i, true);
        bytes_free(&output);
    }
    bit_free(&keep);
    return progress;
}

static const char *simplification(const Node *node)
{
    switch (node->kind) {
    case ARRAY: return "[]";
    case OBJECT: return "{}";
    case STRING: return "\"\"";
    case NUMBER: return "0";
    default: return NULL;
    }
}

static bool json_edit(ReductionContext *ctx, const Input *input, const Node *node, const char *replacement)
{
    size_t count = input->count;
    if (!node->parent && replacement && (node->kind == ARRAY || node->kind == OBJECT)) count = 0;
    if (node->parent == input->root && !replacement) --count;
    if (replacement && strlen(replacement) >= node->token.end - node->token.start) return false;

    Bytes output = {0};
    if (!emit_json(input->raw, input->root, node->id, replacement, NULL, &output)) ctx->error = true;
    bool changed = !ctx->error && try_edit(ctx, &output, count);
    bytes_free(&output);
    return changed;
}

static bool json_walk(ReductionContext *ctx, const Input *input)
{
    Vector queue = {.width = sizeof(Node *)};
    if (!vec_push(&queue, &input->root)) ctx->error = true;
    bool progress = false;
    for (size_t i = 0; i < queue.len && !ctx->stopped && !ctx->error && !progress; ++i) {
        const Node *node = *(Node **)vec_at(&queue, i);
        if (node->parent && json_edit(ctx, input, node, NULL)) { progress = true; break; }
        const char *replacement = simplification(node);
        if (replacement && json_edit(ctx, input, node, replacement)) { progress = true; break; }
        for (size_t j = 0; j < node->count; ++j)
            if (!vec_push(&queue, &node->children[j])) { ctx->error = true; break; }
    }
    vec_free(&queue);
    return progress;
}

int reduce_hierarchical(ReductionContext *ctx)
{
    const Format format = ctx->original->format;
    if (format == TEXT) return reduce_iterative_greedy(ctx);
    if (!ctx->structured && reduce_ddmin(ctx)) return 1;
    bool progress;
    do {
        if (ctx->stopped || ctx->error) break;
        Input input;
        if (!input_parse(&input, &ctx->best, format)) { ctx->error = true; break; }
        if (format == JSON) progress = json_walk(ctx, &input);
        else progress = (ctx->structured && csv_delete_row(ctx, &input)) || csv_edit(ctx, &input);
        input_free(&input);
    } while (progress);
    return ctx->error || ctx->stopped;
}
