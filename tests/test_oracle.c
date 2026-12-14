#include "test_support.h"
#include "cli/cli.h"

void test_oracle(void)
{
    Config cfg = default_config();
    cfg.expect_exit = 7;
    cfg.expect_stdout = "stdout signature";
    cfg.expect_stderr = "stderr signature";
    char *command[] = {"bin/process-fixture", "messages", NULL};
    ProcessResult result = run_process(command, 1000000000u, UINT64_MAX, &cfg);
    assert(classify(&cfg, &result) == FAIL);
    cfg.expect_stderr = "another failure";
    assert(classify(&cfg, &result) == UNRESOLVED);
    cfg.expect_exit = -1;
    cfg.expect_stdout = NULL;
    cfg.expect_stderr = NULL;
    cfg.expect_timeout = true;
    assert(classify(&cfg, &result) == UNRESOLVED);
    process_free(&result);
    result = (ProcessResult){.kind = TIMED_OUT};
    assert(classify(&cfg, &result) == FAIL);
    result.deadline_limited = true;
    assert(classify(&cfg, &result) == UNRESOLVED);
    cfg.expect_timeout = false;
    cfg.expect_exit = 0;
    result = (ProcessResult){.kind = EXITED, .code = 0};
    assert(classify(&cfg, &result) == FAIL);
    cfg.expect_exit = 1;
    assert(classify(&cfg, &result) == PASS);
    result = (ProcessResult){.kind = SIGNALED, .code = SIGUSR1};
    assert(classify(&cfg, &result) == UNRESOLVED);
    cfg.expect_exit = -1;
    cfg.expect_signal = SIGUSR1;
    assert(classify(&cfg, &result) == FAIL);
    cfg.expect_signal = 0;
    cfg.expect_stdout = "outside capture";
    result = (ProcessResult){.kind = EXITED, .code = 0, .out_cut = true};
    assert(classify(&cfg, &result) == UNRESOLVED);
}
