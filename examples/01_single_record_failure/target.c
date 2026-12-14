#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    char row[256];
    if (!fgets(row, sizeof(row), input) || strncmp(row, "item,quantity", 13)) {
        fclose(input);
        fputs("INVALID_FILE_FORMAT\n", stderr);
        return 1;
    }
    while (fgets(row, sizeof(row), input)) {
        char *quantity = strrchr(row, ',');
        if (quantity && strtol(quantity + 1, NULL, 10) < 0) {
            fclose(input);
            fputs("INVALID_QUANTITY\n", stderr);
            return 1;
        }
    }
    return fclose(input) != 0 ? 2 : 0;
}
