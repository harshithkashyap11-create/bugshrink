#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    char token[128];
    int matched = fscanf(input, "%127s", token);
    fclose(input);
    if (matched != 1 || strcmp(token, "FLAKY")) return 0;
    FILE *state = fopen(argv[2], "a+");
    if (!state || fseek(state, 0, SEEK_END)) { if (state) fclose(state); return 2; }
    long attempts = ftell(state);
    if (attempts < 0 || fputc('.', state) == EOF) { fclose(state); return 2; }
    if (fclose(state)) return 2;
    if (attempts % 2 == 0) { fputs("INTERMITTENT\n", stderr); return 1; }
    return 0;
}
