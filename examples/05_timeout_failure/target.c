#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    FILE *input = fopen(argv[1], "r");
    if (!input) return 2;
    char row[256];
    while (fgets(row, sizeof(row), input)) {
        row[strcspn(row, "\r\n")] = 0;
        if (!strcmp(row, "WAIT")) {
            const struct timespec delay = {2, 0};
            (void)nanosleep(&delay, NULL);
            break;
        }
    }
    return fclose(input) != 0 ? 2 : 0;
}
