#include "test_support.h"
#include "cli/cli.h"

#include <errno.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static ProcessResult run(const char *mode, uint64_t timeout, uint64_t deadline, const Config *config)
{
    char *argv[] = {"bin/process-fixture", (char *)mode, NULL};
    return run_process(argv, timeout, deadline, config);
}

static void mark_cancelled(int signo)
{
    (void)signo;
    cancelled = 1;
}

static void interrupt_test(const Config *config)
{
    struct sigaction action = {0}, previous;
    action.sa_handler = mark_cancelled;
    sigemptyset(&action.sa_mask);
    assert(sigaction(SIGINT, &action, &previous) == 0);
    pid_t parent = getpid();
    pid_t sender = fork();
    assert(sender >= 0);
    if (!sender) {
        const struct timespec delay = {0, 25000000};
        (void)nanosleep(&delay, NULL);
        _exit(kill(parent, SIGINT) != 0);
    }
    ProcessResult result = run("sleep", 1000000000u, UINT64_MAX, config);
    assert(result.kind == INTERRUPTED && cancelled);
    process_free(&result);
    int status;
    pid_t waited;
    do waited = waitpid(sender, &status, 0); while (waited < 0 && errno == EINTR);
    assert(waited == sender && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    cancelled = 0;
    assert(sigaction(SIGINT, &previous, NULL) == 0);
}

static void closed_standard_descriptors(const Config *config)
{
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        close(STDIN_FILENO);
        close(STDOUT_FILENO);
        close(STDERR_FILENO);
        ProcessResult result = run("messages", 1000000000u, UINT64_MAX, config);
        bool ok = result.kind == EXITED && result.code == 7 && result.out.len == 17 && result.err.len == 17;
        process_free(&result);
        _exit(ok ? 0 : 1);
    }
    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

void test_execution(void)
{
    Config config = default_config();
    config.capture_limit = 257;
    ProcessResult result = run("pass", 1000000000u, UINT64_MAX, &config);
    assert(result.kind == EXITED && result.code == 0);
    process_free(&result);

    result = run("return-127", 1000000000u, UINT64_MAX, &config);
    assert(result.kind == EXITED && result.code == 127);
    process_free(&result);
    char *missing[] = {"/tmp/bugshrink-fixture-missing-executable", NULL};
    result = run_process(missing, 1000000000u, UINT64_MAX, &config);
    assert(result.kind == LAUNCH_ERROR);
    process_free(&result);

    result = run("signal", 1000000000u, UINT64_MAX, &config);
    assert(result.kind == SIGNALED && result.code == SIGUSR1);
    process_free(&result);
    result = run("sleep", 25000000u, UINT64_MAX, &config);
    assert(result.kind == TIMED_OUT && !result.deadline_limited);
    process_free(&result);
    result = run("sleep", 1000000000u, 25000000u, &config);
    assert(result.kind == TIMED_OUT && result.deadline_limited);
    process_free(&result);

    result = run("flood", 1000000000u, UINT64_MAX, &config);
    assert(result.kind == EXITED && result.code == 7);
    assert(result.out.len == 257 && result.err.len == 257 && result.out_cut && result.err_cut);
    process_free(&result);

    result = run("descendant", 1000000000u, UINT64_MAX, &config);
    assert(result.kind == EXITED && result.code == 0 && result.out.len > 0);
    assert(result.wall_ns < 1000000000u);
    long descendant = strtol((char *)result.out.data, NULL, 10);
    assert(descendant > 0);
    assert(kill((pid_t)descendant, 0) == -1 && errno == ESRCH);
    process_free(&result);
    interrupt_test(&config);
    closed_standard_descriptors(&config);
}
