#include "bugshrink/bugshrink.h"

#include <time.h>

uint64_t monotonic_ns(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return 0;
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

uint64_t elapsed_ns(const ReductionContext *context)
{
    uint64_t spent = monotonic_ns() - context->started_ns;
    if (UINT64_MAX - spent < context->elapsed_before_ns) return UINT64_MAX;
    return spent + context->elapsed_before_ns;
}

uint64_t remaining_ns(const ReductionContext *context)
{
    if (!context->config->duration_ms) return UINT64_MAX;
    uint64_t elapsed = elapsed_ns(context);
    uint64_t limit = context->config->duration_ms * UINT64_C(1000000);
    return elapsed < limit ? limit - elapsed : 0;
}

uint64_t remaining_tests(const ReductionContext *context, bool reserve_final)
{
    const Config *config = context->config;
    if (!config->max_tests) return UINT64_MAX;
    uint64_t used = context->metrics.executions;
    uint64_t remaining = used < config->max_tests ? config->max_tests - used : 0;
    if (!reserve_final) return remaining;
    uint64_t reserve = config->repeat_tests * (config->custom ? 2u : 1u);
    return reserve < remaining ? remaining - reserve : 0;
}
