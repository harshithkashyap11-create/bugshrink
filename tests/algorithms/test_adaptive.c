#include "../test_support.h"
#include "cli/cli.h"

void test_adaptive(void)
{
    test_table(ADAPTIVE, "0xEA", "0", "A\n", true, MIN_VERIFIED);
    Config config = default_config();
    Input input = {.count = 50, .format = TEXT};
    ReductionContext context = {.config = &config, .original = &input, .count = 50, .started_ns = monotonic_ns()};
    const char *reason;
    assert(choose_strategy(&context, 0, 1.0, 0, &reason) == DDMIN);
    context.count = 3;
    input.count = 10;
    assert(choose_strategy(&context, 0, 0.0, 1, &reason) == ITERATIVE);
    assert(choose_strategy(&context, 1, 0.0, 1, &reason) == EXHAUSTIVE);
    config.max_tests = 8;
    assert(choose_strategy(&context, 1, 0.0, 1, &reason) == ALGORITHM_COUNT);
    input.format = JSON;
    assert(choose_strategy(&context, 1, 0.0, 1, &reason) == HIERARCHICAL);
}
