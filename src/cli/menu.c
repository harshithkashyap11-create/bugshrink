#include "cli.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool prompt(const char *message, char *buffer, size_t size)
{
    printf("%s", message);
    fflush(stdout);
    if (!fgets(buffer, (int)size, stdin)) return false;
    size_t length = strlen(buffer);
    if (length && buffer[length - 1] == '\n') buffer[--length] = '\0';
    else if (!feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {}
        puts("Input is too long. Please try again.");
        return false;
    }
    if (length && buffer[length - 1] == '\r') buffer[--length] = '\0';
    return true;
}

static void show_file(const char *path)
{
    FILE *file = fopen(path, "r");
    if (!file) { perror(path); return; }
    int c;
    while ((c = fgetc(file)) != EOF) putchar(c);
    fclose(file);
}

static void examples_menu(void)
{
    char choice[32];
    puts("\nChoose an example");
    puts("1. Greedy reduction (A or B and C)");
    puts("2. Exact minimum (A or B and C)");
    puts("3. DDMin (interacting records)");
    puts("4. Hierarchical JSON reduction");
    puts("5. Adaptive reduction");
    puts("0. Back");
    if (!prompt("Choice: ", choice, sizeof(choice)) || !strcmp(choice, "0")) return;

    const char *algorithm, *input, *target, *signature;
    if (!strcmp(choice, "1") || !strcmp(choice, "2")) {
        algorithm = !strcmp(choice, "1") ? "greedy" : "exhaustive";
        input = "examples/03_multiple_failure_patterns/input.txt";
        target = "bin/examples/03_multiple_failure_patterns";
        signature = "ALT_FAILURE";
    } else if (!strcmp(choice, "3") || !strcmp(choice, "5")) {
        algorithm = !strcmp(choice, "3") ? "ddmin" : "adaptive";
        input = "examples/02_interacting_records/input.txt";
        target = "bin/examples/02_interacting_records";
        signature = "RECORD_CONFLICT";
    } else if (!strcmp(choice, "4")) {
        algorithm = "hierarchical";
        input = "examples/07_hierarchical_json/input.json";
        target = "bin/examples/07_hierarchical_json";
        signature = "NESTED_FAILURE";
    } else {
        puts("Invalid choice.");
        return;
    }

    if (access(target, X_OK)) {
        puts("Example programs are missing. Run 'make examples' from the project folder.");
        return;
    }
    char output[] = "/tmp/bugshrink-menu.XXXXXX";
    int fd = mkstemp(output);
    if (fd < 0) { perror("temporary file"); return; }
    close(fd);
    char *args[] = {"bugshrink", "reduce", (char *)input, "--algorithm", (char *)algorithm,
                    "--expect-exit", "1", "--expect-stderr", (char *)signature,
                    "--verify-minimality", "--output", output, "--force", "--",
                    (char *)target, "{input}", NULL};
    printf("\nOriginal input\n");
    show_file(input);
    printf("\nRunning %s...\n", algorithm);
    int result = commands((int)(sizeof(args) / sizeof(args[0]) - 1), args);
    if (result == 0 || result == 5) {
        puts("\nReduced input");
        show_file(output);
        putchar('\n');
    } else printf("Reduction ended with status %d.\n", result);
    unlink(output);
}

static void custom_reduction(void)
{
    char input[4096], output[4096], compiler[4096];
    puts("\nReduce a C compiler error");
    if (!prompt("Input file: ", input, sizeof(input)) || !*input ||
        !prompt("Compiler [gcc]: ", compiler, sizeof(compiler)) ||
        !prompt("Output file: ", output, sizeof(output)) || !*output) return;
    size_t start = 0, length = strlen(compiler);
    while (isspace((unsigned char)compiler[start])) ++start;
    while (length > start && isspace((unsigned char)compiler[length - 1])) --length;
    memmove(compiler, compiler + start, length - start);
    compiler[length - start] = '\0';
    if (!*compiler) strcpy(compiler, "gcc");

    Config config = default_config();
    char *check[] = {compiler, "-x", "c", "-fsyntax-only", input, NULL};
    ProcessResult result = run_process(check, config.timeout_ms * UINT64_C(1000000),
                                       UINT64_MAX, &config);
    if (result.kind != EXITED || result.code != 1 || result.err_cut || !result.err.data) {
        if (result.kind == LAUNCH_ERROR) puts("Could not start the compiler. Check its name or path.");
        else if (result.kind == TIMED_OUT) puts("The compiler timed out.");
        else if (result.kind == EXITED && result.code == 0) puts("The compiler found no error in the input file.");
        else puts("Could not identify a compiler error. Check the file and compiler.");
        process_free(&result);
        return;
    }
    char *diagnostic = strstr((char *)result.err.data, "error:");
    if (!diagnostic) {
        puts("The compiler did not provide a recognizable error message.");
        process_free(&result);
        return;
    }
    char *end = strchr(diagnostic, '\n');
    if (end) *end = '\0';
    printf("\nPreserving compiler message: %s\n", diagnostic);
    char *args[] = {"bugshrink", "reduce", input, "--format", "text",
                    "--algorithm", "ddmin", "--expect-exit", "1",
                    "--expect-stderr", diagnostic, "--output", output,
                    "--", compiler, "-x", "c", "-fsyntax-only", "{input}", NULL};
    int status = commands((int)(sizeof(args) / sizeof(args[0]) - 1), args);
    if (status == 0 || status == 5) printf("\nResult saved to %s\n", output);
    else printf("\nReduction ended with status %d. Check the input and compiler.\n", status);
    process_free(&result);
}

int interactive_menu(void)
{
    char choice[32];
    for (;;) {
        puts("\n========================================");
        puts("              BUGSHRINK");
        puts("   Less input. Same failure.");
        puts("========================================");
        puts("1. Try an example");
        puts("2. Reduce my own input");
        puts("3. List algorithms");
        puts("4. Command-line help");
        puts("0. Exit");
        if (!prompt("Choice: ", choice, sizeof(choice))) return 0;
        if (!strcmp(choice, "0")) return 0;
        if (!strcmp(choice, "1")) examples_menu();
        else if (!strcmp(choice, "2")) custom_reduction();
        else if (!strcmp(choice, "3")) {
            char *args[] = {"bugshrink", "algorithms", NULL};
            (void)commands(2, args);
        } else if (!strcmp(choice, "4")) help();
        else puts("Invalid choice. Enter a number from 0 to 4.");
    }
}
