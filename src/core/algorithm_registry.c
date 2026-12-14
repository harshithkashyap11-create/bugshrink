#include "bugshrink/bugshrink.h"

const ReductionAlgorithm algorithms[ALGORITHM_COUNT] = {
    [EXHAUSTIVE] = {"exhaustive", "src/algorithms/brute_force/exhaustive_search.c", "Increasing-cardinality exact enumeration", reduce_exhaustive, true},
    [GREEDY] = {"greedy", "src/algorithms/greedy/greedy_removal.c", "One deletion pass in input order", reduce_greedy, false},
    [ITERATIVE] = {"iterative-greedy", "src/algorithms/greedy/iterative_greedy.c", "Delete until a pass makes no progress", reduce_iterative_greedy, false},
    [DDMIN] = {"ddmin", "src/algorithms/divide_and_conquer/delta_debugging.c", "Test partitions and complements", reduce_ddmin, false},
    [BACKTRACK] = {"backtracking", "src/algorithms/backtracking/subset_search.c", "Exact include/exclude traversal", reduce_backtracking, true},
    [BOUND] = {"branch-bound", "src/algorithms/branch_and_bound/exact_reduction.c", "Exact traversal with cardinality pruning", reduce_branch_and_bound, true},
    [HIERARCHICAL] = {"hierarchical", "src/algorithms/hierarchical/hierarchical_reduction.c", "Reduce rows or walk and simplify a document tree", reduce_hierarchical, false},
    [ADAPTIVE] = {"adaptive", "src/algorithms/hybrid/adaptive_reduction.c", "Select stages based on observed reduction and cost", reduce_adaptive, false}
};

bool exact_ready(ReductionContext *ctx)
{
    if (ctx->original->count > ctx->config->exact_limit || ctx->structured) {
        if (!ctx->config->quiet)
            fprintf(stderr, "[ !! ] Exact search requires a deletion-only state and at most %zu original elements\n",
                    ctx->config->exact_limit);
        ctx->search_cutoff = true;
        return false;
    }
    ctx->smallest_unknown = SIZE_MAX;
    return !ctx->error && !ctx->stopped;
}

void exact_finish(ReductionContext *ctx)
{
    ctx->optimal = !ctx->error && !ctx->stopped && !cancelled && ctx->smallest_unknown >= ctx->count;
}
