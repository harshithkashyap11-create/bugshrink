#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int table(const char *fail, const char *unknown, const char *path)
{
    FILE *input = fopen(path, "rb");
    if (!input) return 2;
    unsigned subset = 0;
    char line[10];
    while (fgets(line, sizeof(line), input)) {
        if (line[0] >= 'A' && line[0] <= 'C' &&
            (line[1] == '\0' || line[1] == '\n' || line[1] == '\r'))
            subset |= 1u << (unsigned)(line[0] - 'A');
    }
    if (fclose(input)) return 2;
    if (strtoul(unknown, NULL, 0) & (1u << subset)) return 2;
    return (strtoul(fail, NULL, 0) & (1u << subset)) ? 1 : 0;
}

static int flood(void)
{
    char block[4096];
    memset(block, 'x', sizeof(block));
    for (unsigned i = 0; i < 256; ++i) {
        if (write(STDOUT_FILENO, block, sizeof(block)) != (ssize_t)sizeof(block) ||
            write(STDERR_FILENO, block, sizeof(block)) != (ssize_t)sizeof(block)) return 2;
    }
    return 7;
}

static int sleep_seconds(void)
{
    struct timespec delay = {2, 0};
    (void)nanosleep(&delay, NULL);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 5 && !strcmp(argv[1], "table")) return table(argv[2], argv[3], argv[4]);
    if (argc == 3 && !strcmp(argv[1], "consume")) return unlink(argv[2]) == 0 ? 1 : 2;
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "flood")) return flood();
    if (!strcmp(argv[1], "signal")) { raise(SIGUSR1); return 2; }
    if (!strcmp(argv[1], "sleep")) return sleep_seconds();
    if (!strcmp(argv[1], "return-127")) return 127;
    if (!strcmp(argv[1], "descendant")) {
        pid_t child = fork();
        if (child < 0) return 2;
        if (!child) return sleep_seconds();
        printf("%ld\n", (long)child);
        return 0;
    }
    if (!strcmp(argv[1], "messages")) {
        puts("stdout signature");
        fputs("stderr signature\n", stderr);
        return 7;
    }
    return 0;
}
