#include "test_support.h"
#include "cli/cli.h"

#include <errno.h>
#include <limits.h>
#include <unistd.h>

void test_table(Algorithm algorithm, const char *fail, const char *unknown, const char *wanted,
                bool optimal, Minimality minimality)
{
    Bytes raw = literal("A\nB\nC\n");
    Input input;
    assert(input_parse(&input, &raw, TEXT));
    char *target[] = {"bin/process-fixture", "table", (char *)fail, (char *)unknown, "{input}", NULL};
    Config config = default_config();
    config.input = "fixture.txt";
    config.target = target;
    config.target_count = 5;
    config.expect_exit = 1;
    config.algorithm = algorithm;
    config.quiet = true;
    config.verify_minimality = true;
    config.max_tests = 200;
    ReductionContext context;
    assert(context_init(&context, &config, &input));
    char directory[PATH_MAX];
    assert((size_t)snprintf(directory, sizeof(directory), "%s", context.workspace) < sizeof(directory));
    assert(reduction_run(&context, false) == 0);
    assert(context.final_attempted && context.final == FAIL);
    expect_bytes(&context.best, wanted);
    assert(context.optimal == optimal);
    assert(context.minimality == minimality);
    context_free(&context);
    assert(access(directory, F_OK) == -1 && errno == ENOENT);
    input_free(&input);
}

int main(void)
{
    void (*tests[])(void) = {test_data_structures, test_parsers, test_execution, test_oracle, test_cache_budget,
                             test_exhaustive, test_greedy, test_ddmin, test_backtracking, test_branch_bound,
                             test_hierarchical, test_adaptive};
    for (size_t i = 0; i < sizeof(tests) / sizeof(*tests); ++i) tests[i]();
    printf("%zu C test groups passed\n", sizeof(tests) / sizeof(*tests));
    return 0;
}
