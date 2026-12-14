#include "bugshrink/bugshrink.h"

static bool csv_record(const Bytes *raw, size_t *position, size_t end, size_t *count, Vector *fields)
{
    const unsigned char *data = raw->data;
    size_t at = *position;
    *count = 0;
    for (;;) {
        size_t start = at;
        if (at < end && data[at] == '"') {
            ++at;
            for (;;) {
                if (at == end || data[at] == 0) return false;
                if (data[at++] == '"') {
                    if (at == end || data[at] != '"') break;
                    ++at;
                }
            }
        } else {
            while (at < end && data[at] != ',' && data[at] != '\r' && data[at] != '\n') {
                if (data[at] == '"' || data[at] == 0) return false;
                ++at;
            }
        }
        Span field = {start, at};
        if (fields && !vec_push(fields, &field)) return false;
        ++*count;
        if (at == end) break;
        if (data[at] == ',') {
            ++at;
            continue;
        }
        if (data[at] == '\r') {
            if (end - at < 2 || data[at + 1] != '\n') return false;
            ++at;
        }
        if (data[at++] != '\n') return false;
        break;
    }
    *position = at;
    return true;
}

bool csv_fields(const Bytes *raw, Span row, Vector *fields)
{
    size_t count;
    return csv_record(raw, &row.start, row.end, &count, fields) && row.start == row.end;
}

bool parse_csv(Input *input)
{
    size_t at = 0;
    while (at < input->raw->len) {
        size_t start = at, columns;
        if (!csv_record(input->raw, &at, input->raw->len, &columns, NULL)) return false;
        if (!input->records.len) input->columns = columns;
        if (columns != input->columns) return false;
        Span row = {start, at};
        if (!vec_push(&input->records, &row)) return false;
    }
    input->count = input->records.len ? input->records.len - 1 : 0;
    return true;
}
