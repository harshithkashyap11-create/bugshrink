#include <stdbool.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    bool a = false, b = false, c = false;
    char row[256];
    while (fgets(row, sizeof(row), input)) {
        row[strcspn(row, "\r\n")] = 0;
        a |= !strcmp(row, "A");
        b |= !strcmp(row, "B");
        c |= !strcmp(row, "C");
    }
    if (fclose(input)) return 2;
    if (a || (b && c)) { fputs("ALT_FAILURE\n", stderr); return 1; }
    return 0;
}
