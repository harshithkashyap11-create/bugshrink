#include <stdbool.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    bool left = false, right = false;
    char row[256];
    while (fgets(row, sizeof(row), input)) {
        row[strcspn(row, "\r\n")] = 0;
        left |= !strcmp(row, "OPEN");
        right |= !strcmp(row, "CLOSE");
    }
    if (fclose(input)) return 2;
    if (left && right) { fputs("RECORD_CONFLICT\n", stderr); return 1; }
    return 0;
}
