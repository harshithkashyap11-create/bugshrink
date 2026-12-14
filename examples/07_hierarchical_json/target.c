#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static int next_nonspace(FILE *file)
{
    int c;
    do c = fgetc(file); while (c == ' ' || c == '\t' || c == '\r' || c == '\n');
    return c;
}

static void read_string(FILE *file, char word[16])
{
    size_t len = 0;
    bool fits = true;
    int c;
    while ((c = fgetc(file)) != EOF && c != '"') {
        if (c == '\\') { fits = false; (void)fgetc(file); }
        else if (len < 15) word[len++] = (char)c;
        else fits = false;
    }
    word[fits ? len : 0] = 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    int depth = 0, c;
    bool outer = false;
    while ((c = next_nonspace(input)) != EOF) {
        if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') {
            --depth;
            if (depth < 2) outer = false;
        } else if (c == '"') {
            char word[16];
            read_string(input, word);
            int after = next_nonspace(input);
            if (after != ':') {
                if (after != EOF) (void)ungetc(after, input);
                continue;
            }
            int first = next_nonspace(input);
            if (depth == 1 && !strcmp(word, "outer")) outer = first == '{';
            if (depth == 2 && outer && !strcmp(word, "trigger") && first == 't' &&
                fgetc(input) == 'r' && fgetc(input) == 'u' && fgetc(input) == 'e') {
                fclose(input);
                fputs("NESTED_FAILURE\n", stderr);
                return 1;
            }
            if (first != EOF && !(depth == 2 && outer && !strcmp(word, "trigger") && first == 't'))
                (void)ungetc(first, input);
        }
    }
    return fclose(input) != 0 ? 2 : 0;
}
