#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 8 || strcmp(argv[2], "exit") || strcmp(argv[3], "0") || strcmp(argv[6], "0")) return 2;
    FILE *out = fopen(argv[4], "r");
    if (!out) return 2;
    unsigned expected, actual;
    int count = fscanf(out, "expected=%u actual=%u", &expected, &actual);
    if (fclose(out)) return 2;
    return count == 2 && expected != actual ? 1 : 0;
}
