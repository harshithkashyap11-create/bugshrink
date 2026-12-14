#include "bugshrink/bugshrink.h"

int reduce_iterative_greedy(ReductionContext *ctx)
{
    size_t previous;
    do {
        previous = ctx->count;
        if (reduce_greedy(ctx)) return 1;
    } while (ctx->count < previous && ctx->count > 0);
    return 0;
}
