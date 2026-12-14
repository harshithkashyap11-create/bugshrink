# Design and Analysis of Algorithms syllabus

| Unit | Project application | Evidence |
|---|---|---|
| I. Algorithm analysis | Asymptotic analysis, recursion, time and space bounds, and empirical metrics | [Complexity analysis](docs/COMPLEXITY_ANALYSIS.md), [metrics](src/analysis/performance_metrics.c), [benchmarks](docs/BENCHMARK_REPORT.md) |
| II. Divide and Conquer and Greedy | Contiguous partitioning and complement tests. DDMin uses a divide-and-conquer-style partition schedule. Greedy demonstrates irrevocable local decisions and iterative reconsideration | [Partitioning](src/algorithms/divide_and_conquer/partition.c), [DDMin](src/algorithms/divide_and_conquer/delta_debugging.c), [greedy](src/algorithms/greedy/greedy_removal.c), [iterative](src/algorithms/greedy/iterative_greedy.c), [tests](tests/algorithms/) |
| III. Dynamic Programming | Limited coverage through reuse of evaluated candidate states. The oracle cache stores complete observations. Classical DP would additionally require an optimal-substructure recurrence | [Hash table](src/data_structures/hash_table.c), [evaluator](src/core/candidate_evaluator.c), [cache and budget tests](tests/test_cache_budget.c) |
| IV. Backtracking and Branch and Bound | Include/exclude state-space tree, restored recursion state, admissible retained-cardinality bound and verified incumbents | [Backtracking](src/algorithms/backtracking/subset_search.c), [bounded search](src/algorithms/branch_and_bound/exact_reduction.c), [bound](src/algorithms/branch_and_bound/search_bounds.c), [exact tests](tests/algorithms/test_branch_bound.c) |
| V. Computational complexity | Exponential subset search, practical scalability, heuristic quality, minimality and exact optimum | [Enumeration](src/algorithms/brute_force/exhaustive_search.c), [adaptive selection](src/algorithms/hybrid/strategy_selection.c), [minimality](src/core/minimality_checker.c), [analysis](docs/ALGORITHMS.md) |

The exponential enumeration bound describes the implemented black-box search. Formal complexity-class claims would require a precise decision problem, oracle model and reduction proof.
