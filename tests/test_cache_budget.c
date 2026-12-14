#include "test_support.h"
#include "cli/cli.h"

static void collisions(void)
{
    Cache cache = {0};
    Bytes a = literal("alpha"), b = literal("apple"), c = literal("aloha");
    OracleResult verdict;
    cache_put(&cache, &a, 1, FAIL);
    cache_put(&cache, &b, 1, PASS);
    for (uint64_t i = 2; i < 64; ++i) cache_put(&cache, &a, i, FAIL);
    assert(cache_get(&cache, &a, 1, &verdict) && verdict == FAIL);
    assert(cache_get(&cache, &b, 1, &verdict) && verdict == PASS);
    assert(!cache_get(&cache, &c, 1, &verdict));
    cache_free(&cache);
}

void test_cache_budget(void)
{
    collisions();
    Bytes raw = literal("A\nB\nC\n"), unknown = literal(""), good = literal("A\n");
    Input input;
    assert(input_parse(&input, &raw, TEXT));
    char *target[] = {"bin/process-fixture", "table", "0xEA", "1", "{input}", NULL};
    Config cfg = default_config();
    cfg.target = target;
    cfg.target_count = 5;
    cfg.expect_exit = 1;
    cfg.quiet = true;
    ReductionContext ctx;

    assert(context_init(&ctx, &cfg, &input));
    assert(evaluate_candidate(&ctx, &good, false, false, false) == FAIL);
    assert(evaluate_candidate(&ctx, &good, false, false, false) == FAIL);
    assert(ctx.metrics.cache_hits == 1 && ctx.metrics.executions == 1);
    assert(evaluate_candidate(&ctx, &unknown, false, false, false) == UNRESOLVED);
    assert(evaluate_candidate(&ctx, &unknown, false, false, false) == UNRESOLVED);
    assert(ctx.metrics.cache_hits == 1 && ctx.metrics.executions == 3);
    context_free(&ctx);

    cfg.no_cache = true;
    cfg.repeat_tests = 2;
    cfg.max_tests = 6;
    assert(context_init(&ctx, &cfg, &input));
    assert(evaluate_candidate(&ctx, &good, false, true, false) == FAIL);
    assert(evaluate_candidate(&ctx, &good, false, true, false) == FAIL);
    assert(evaluate_candidate(&ctx, &good, false, true, false) == UNRESOLVED);
    assert(ctx.stopped && ctx.metrics.executions == 4 && !ctx.metrics.cache_hits);
    assert(evaluate_candidate(&ctx, &good, true, false, false) == FAIL);
    assert(ctx.metrics.executions == 6);
    context_free(&ctx);

    char *consumer[] = {"bin/process-fixture", "consume", "{input}", NULL};
    cfg.target = consumer;
    cfg.target_count = 3;
    cfg.max_tests = 0;
    assert(context_init(&ctx, &cfg, &input));
    assert(evaluate_candidate(&ctx, &good, false, false, false) == FAIL);
    assert(ctx.metrics.executions == 2);
    context_free(&ctx);

    cfg.max_tests = 0;
    cfg.repeat_tests = 1;
    cfg.duration_ms = 1;
    assert(context_init(&ctx, &cfg, &input));
    ctx.elapsed_before_ns = 2000000u;
    assert(evaluate_candidate(&ctx, &good, false, false, false) == UNRESOLVED);
    assert(ctx.stopped && !ctx.metrics.executions);
    context_free(&ctx);
    input_free(&input);
}
