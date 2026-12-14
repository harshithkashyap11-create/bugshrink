#include "bugshrink/bugshrink.h"

const char *format_name(Format format)
{
    switch (format) {
    case TEXT: return "text";
    case CSV: return "csv";
    case JSON: return "json";
    }
    return "unknown";
}

bool input_parse(Input *input, const Bytes *raw, Format format)
{
    *input = (Input){.raw = raw, .format = format, .records = {.width = sizeof(Span)}};
    bool valid;
    switch (format) {
    case TEXT: valid = parse_text(input); break;
    case CSV: valid = parse_csv(input); break;
    case JSON:
        input->root = parse_json(raw);
        if (input->root) input->count = input->root->count;
        valid = input->root != NULL;
        break;
    default: valid = false; break;
    }
    if (!valid) input_free(input);
    return valid;
}

void input_free(Input *input)
{
    vec_free(&input->records);
    tree_free(input->root);
    *input = (Input){0};
}

bool json_kept_key(const Input *input, const char *key)
{
    if (!key) return true;
    if (input->format != JSON || input->root->kind != OBJECT) return false;
    for (size_t i = 0; i < input->root->count; ++i)
        if (json_key_equal(input->raw, input->root->children[i]->key, key)) return true;
    return false;
}

bool render_subset(const Input *input, const Bitset *subset, Bytes *out)
{
    if (subset->size != input->count) return false;
    if (bit_count(subset) == input->count) return bytes_copy(out, input->raw);
    if (input->format == JSON) return emit_json(input->raw, input->root, SIZE_MAX, NULL, subset, out);

    size_t first = input->format == CSV && input->records.len > 0 ? 1u : 0u;
    for (size_t i = 0; i < input->records.len; ++i) {
        if (i < first || bit_get(subset, i - first)) {
            const Span *span = vec_at(&input->records, i);
            if (!bytes_add(out, input->raw->data + span->start, span->end - span->start)) return false;
        }
    }
    return bytes_add(out, NULL, 0);
}
