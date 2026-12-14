#include "bugshrink/bugshrink.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    int read_fd, write_fd;
    Bytes *capture;
    bool *cut;
} Channel;

static void close_fd(int *fd)
{
    if (*fd >= 0) close(*fd);
    *fd = -1;
}

static bool protect_fd(int *fd)
{
    if (*fd > STDERR_FILENO) return fcntl(*fd, F_SETFD, FD_CLOEXEC) == 0;
    int replacement = fcntl(*fd, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
    close_fd(fd);
    *fd = replacement;
    return replacement >= 0;
}

static bool open_channel(Channel *channel)
{
    int fds[2];
    if (pipe(fds)) return false;
    channel->read_fd = fds[0];
    channel->write_fd = fds[1];
    return protect_fd(&channel->read_fd) && protect_fd(&channel->write_fd) &&
           fcntl(channel->read_fd, F_SETFL, O_NONBLOCK) == 0;
}

static bool limit_resource(int resource, uint64_t value)
{
    struct rlimit limits;
    if (getrlimit(resource, &limits)) return false;
    rlim_t requested = (rlim_t)value;
    if (limits.rlim_cur > requested) limits.rlim_cur = requested;
    return setrlimit(resource, &limits) == 0;
}

static void child_exec(Channel channels[3], char *const *argv, const Config *config)
{
    for (size_t i = 0; i < 3; ++i) close_fd(&channels[i].read_fd);
    int in = open("/dev/null", O_RDONLY);
    if (in < 0 || setpgid(0, 0) || dup2(in, STDIN_FILENO) < 0 ||
        dup2(channels[0].write_fd, STDOUT_FILENO) < 0 ||
        dup2(channels[1].write_fd, STDERR_FILENO) < 0 ||
        !limit_resource(RLIMIT_CORE, 0) ||
        (config->memory_mib && !limit_resource(RLIMIT_AS, config->memory_mib * 1048576u)) ||
        (config->cpu_sec && !limit_resource(RLIMIT_CPU, config->cpu_sec))) {
        goto launch_failed;
    }
    if (in != STDIN_FILENO) close_fd(&in);
    if (channels[0].write_fd != STDOUT_FILENO) close_fd(&channels[0].write_fd);
    if (channels[1].write_fd != STDERR_FILENO) close_fd(&channels[1].write_fd);
    execvp(argv[0], argv);

launch_failed:;
    int error = errno;
    ssize_t count;
    do count = write(channels[2].write_fd, &error, sizeof(error)); while (count < 0 && errno == EINTR);
    if (in > STDERR_FILENO) close_fd(&in);
    for (size_t i = 0; i < 3; ++i) close_fd(&channels[i].write_fd);
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
    _exit(127);
}

static bool drain(Channel *channel, size_t limit)
{
    unsigned char buffer[8192];
    for (unsigned round = 0; round < 16 && channel->read_fd >= 0; ++round) {
        ssize_t count = read(channel->read_fd, buffer, sizeof(buffer));
        if (!count) { close_fd(&channel->read_fd); return true; }
        if (count < 0) {
            if (errno == EINTR) continue;
            return errno == EAGAIN || errno == EWOULDBLOCK;
        }
        size_t copy = (size_t)count;
        size_t space = limit - channel->capture->len;
        if (copy > space) { copy = space; *channel->cut = true; }
        if (copy && !bytes_add(channel->capture, buffer, copy)) return false;
    }
    return true;
}

static void terminate_group(pid_t child)
{
    (void)kill(-child, SIGKILL);
    (void)kill(child, SIGKILL);
}

ProcessResult run_process(char *const *argv, uint64_t timeout_ns, uint64_t session_ns, const Config *config)
{
    ProcessResult result = {.kind = RUN_ERROR};
    bool error_cut = false;
    Bytes launch = {0};
    Channel channels[] = {
        {-1, -1, &result.out, &result.out_cut},
        {-1, -1, &result.err, &result.err_cut},
        {-1, -1, &launch, &error_cut}
    };
    uint64_t start = monotonic_ns();
    uint64_t limit = timeout_ns < session_ns ? timeout_ns : session_ns;
    if (prctl(PR_SET_CHILD_SUBREAPER, 1L, 0L, 0L, 0L)) goto cleanup;
    for (size_t i = 0; i < 3; ++i) if (!open_channel(&channels[i])) goto cleanup;
    pid_t child = fork();
    if (child < 0) goto cleanup;
    if (!child) child_exec(channels, argv, config);
    (void)setpgid(child, child);
    for (size_t i = 0; i < 3; ++i) close_fd(&channels[i].write_fd);

    int status = 0;
    struct rusage usage = {0};
    bool reaped = false, failed = false;
    while (!reaped) {
        pid_t state = wait4(child, &status, WNOHANG, &usage);
        if (state == child) { reaped = true; break; }
        if (state < 0 && errno != EINTR) { failed = true; break; }
        uint64_t spent = monotonic_ns() - start;
        if (cancelled) { result.kind = INTERRUPTED; break; }
        if (spent >= limit) {
            result.kind = TIMED_OUT;
            result.deadline_limited = session_ns <= timeout_ns;
            break;
        }
        uint64_t interval = (limit - spent) / 1000000u;
        if (interval > 5) interval = 5;
        struct pollfd fds[3];
        for (size_t i = 0; i < 3; ++i) fds[i] = (struct pollfd){channels[i].read_fd, POLLIN, 0};
        if (poll(fds, 3, (int)interval) < 0 && errno != EINTR) { failed = true; break; }
        for (size_t i = 0; i < 3; ++i) {
            if (fds[i].revents &&
                !drain(&channels[i], i == 2 ? sizeof(int) : config->capture_limit)) failed = true;
        }
        if (failed) break;
    }
    if (reaped) (void)kill(-child, SIGKILL);
    else {
        terminate_group(child);
        pid_t state;
        do state = wait4(child, &status, 0, &usage); while (state < 0 && errno == EINTR);
        reaped = state == child;
    }
    /* Orphaned children in the target group are adopted here on Linux. */
    for (;;) {
        pid_t adopted = waitpid(-child, NULL, 0);
        if (adopted < 0 && errno != EINTR) break;
    }
    for (size_t i = 0; i < 3; ++i)
        if (!drain(&channels[i], i == 2 ? sizeof(int) : config->capture_limit)) failed = true;

    if (usage.ru_maxrss > 0) result.rss_kib = (uint64_t)usage.ru_maxrss;
    if (failed || !reaped) result.kind = RUN_ERROR;
    else if (launch.len) result.kind = LAUNCH_ERROR;
    else if (result.kind != TIMED_OUT && result.kind != INTERRUPTED) {
        if (WIFEXITED(status)) { result.kind = EXITED; result.code = WEXITSTATUS(status); }
        else if (WIFSIGNALED(status)) { result.kind = SIGNALED; result.code = WTERMSIG(status); }
    }

cleanup:
    for (size_t i = 0; i < 3; ++i) {
        close_fd(&channels[i].read_fd);
        close_fd(&channels[i].write_fd);
    }
    bytes_free(&launch);
    result.wall_ns = monotonic_ns() - start;
    return result;
}

void process_free(ProcessResult *result)
{
    bytes_free(&result->out);
    bytes_free(&result->err);
}
