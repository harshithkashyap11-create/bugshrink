#include "bugshrink/bugshrink.h"

bool parse_text(Input *input)
{
    const Bytes *raw = input->raw;
    size_t start = 0;
    for (size_t i = 0; i < raw->len; ++i) {
        if (raw->data[i] == '\n') {
            Span line = {start, i + 1};
            if (!vec_push(&input->records, &line)) return false;
            start = i + 1;
        }
    }
    if (start < raw->len) {
        Span last_line = {start, raw->len};
        if (!vec_push(&input->records, &last_line)) return false;
    }
    input->count = input->records.len;
    return true;
}
