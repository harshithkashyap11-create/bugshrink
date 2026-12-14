#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum State { AT_FIELD_START, UNQUOTED, QUOTED, AFTER_QUOTE };

static int record(FILE *file, bool *trigger)
{
    enum State state = AT_FIELD_START;
    unsigned columns = 1, matched = 0;
    const char expected[] = "trigger,quoted";
    bool saw_content = false;
    bool matches = true;
    int c;
    while ((c = fgetc(file)) != EOF) {
        saw_content = true;
        if (state != QUOTED && (c == '\n' || c == '\r')) {
            if (c == '\r' && fgetc(file) != '\n') return -1;
            break;
        }
        if (state != QUOTED && c == ',') { ++columns; state = AT_FIELD_START; continue; }
        if (c == '"') {
            if (state == AT_FIELD_START || state == AFTER_QUOTE) state = QUOTED;
            else if (state == QUOTED) { state = AFTER_QUOTE; continue; }
            else return -1;
            if (state == QUOTED && columns == 2 && matched) matches = false;
            continue;
        }
        if (state == AFTER_QUOTE) return -1;
        if (state == AT_FIELD_START) state = UNQUOTED;
        if (columns == 2 && matches) {
            if (matched >= sizeof(expected) - 1 || c != expected[matched]) matches = false;
            else ++matched;
        }
    }
    if (ferror(file) || state == QUOTED) return -1;
    if (!saw_content) return 0;
    if (columns != 3) return -1;
    *trigger = matches && matched == sizeof(expected) - 1;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    char header[64];
    bool match = false, row_match;
    int state = -1;
    if (fgets(header, sizeof(header), input) &&
        (!strcmp(header, "id,note,comment\n") || !strcmp(header, "id,note,comment\r\n"))) {
        while ((state = record(input, &row_match)) > 0) match |= row_match;
    }
    fclose(input);
    if (state < 0) { fputs("INVALID_FILE_FORMAT\n", stderr); return 1; }
    if (match) { fputs("QUOTED_RECORD_FAILURE\n", stderr); return 1; }
    return 0;
}
