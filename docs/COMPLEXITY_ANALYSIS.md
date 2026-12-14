# Complexity analysis

Let \(n\) be the original deletion-unit count, \(b\) the input bytes, \(q\) the candidate evaluations, and \(t_i\) the actual duration of process launch \(i\). Algorithmic test bounds count evaluator calls. Cache hits, repeated trials, custom oracles and the fresh verification checks change the number of process launches.

| Method | Candidate evaluations | Auxiliary search state |
|---|---|---|
| Single-pass greedy | At most \(n\). Zero for an empty input | A trial bitset of \(\lceil n/8\rceil\) bytes |
| Iterative greedy | \(O(n^2)\). One complete no-progress pass is \(O(n)\). Up to \(n\) extra final deletion checks | One live trial, plus the minimality check model |
| DDMin | \(O(n^2)\). One test when the empty candidate fails. Favourable geometric shrinkage at constant trials per round gives \(O(\log n)\) calls | One trial bitset and scalar partition bounds |
| Exhaustive | Up to \(2^n-1\) candidates smaller than the original. One evaluation when empty is optimal and \(n>0\) | One trial bitset and \(O(n)\) recursion |
| Backtracking | At most \(2^n-1\) candidate leaves. Worst-case \(2^{n+1}-1\) visited states | Bitset and \(O(n)\) recursion |
| Branch and Bound | Worst-case \(O(2^n)\) evaluations and nodes, plus the greedy seed pass. Strong incumbents eliminate much of the tree | Bitset and \(O(n)\) recursion |
| Hierarchical | One DDMin stage plus up to \(O(v)\) proposals per local search over \(v\) rows, fields or tree nodes | Input model, one candidate buffer, and a breadth-first queue |
| Adaptive | Sum of the selected stages and at most eight coarse rounds. Optional exact enumeration is gated at twelve original units | Peak auxiliary search space of its active stage |

Backtracking's full binary tree satisfies \(T(n)=2T(n-1)+O(1)\) for decision-state work before evaluator costs. Exhaustive cardinality enumeration uses \(\sum_{k=0}^{n}\binom{n}{k}=2^n\). Branch and Bound has the same worst-case order, but with a current incumbent \(k\) it avoids completing states that already retain \(k\) elements. It can evaluate only leaves with fewer than \(k\) retained elements. A stronger bound reduces this count only when it remains admissible for arbitrary predicates.

A partition scan costs \(O(n)\), since the mask retains positions in the original universe. Text and CSV parsing cost \(O(b)\), as does JSON parsing for supported documents. JSON tree storage is \(O(v)\) nodes. Rendering a flat candidate scans original elements, copies retained bytes, and uses \(O(b)\) output storage in the worst case. Hierarchical full serialisation is linear in nodes plus bytes. With no byte-increasing edits, each accepted same-cardinality structured proposal reduces at least one byte. Cardinality decreases at most \(n\) times. The implemented CSV and JSON edits remove bytes or shorten values, so at most \(b\) successful structured edits are possible.

Vector end insertion costs amortised \(O(1)\) for fixed-width elements. Middle insertion and deletion shift \(O(v)\) elements. Bit tests and updates are \(O(1)\). Copy and popcount scan \(\lceil n/8\rceil\) bytes. Hash table lookup is expected constant in the number of occupied buckets under well-distributed hashes, plus \(O(b)\) to hash the candidate and compare matching bytes. A collision-heavy bucket can require linear traversal of its entries.

Full wall time accumulates candidate creation, parsing and hashing, process startup, I/O and \(\sum_i t_i\). Checkpointed runs also rewrite a snapshot after accepted changes. Comparisons report measured wall time. Average-case oracle-call bounds depend on a defined distribution over predicates and inputs, so the benchmark presents observed timings and trial variability.
