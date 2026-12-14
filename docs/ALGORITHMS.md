# Reduction algorithms

Let \(I=(e_1,\ldots,e_n)\) and let \(S\) be an order-preserving subsequence of \(I\). The deletion objective is to minimise \(|S|\) subject to \(F(S)=\mathrm{FAIL}\). PASS is a conclusive negative and UNRESOLVED represents an inconclusive observation. All algorithms begin with a verified incumbent. They replace it only with an independently evaluated FAIL of lower objective value. Under a deterministic oracle, induction gives a failing incumbent at every successful step.

A 1-minimal result has no smaller failing neighbour obtainable by deleting one element. A global minimum has no smaller feasible failing subsequence anywhere in the original universe. For the predicate \(A\lor(B\land C)\), \(BC\) is 1-minimal and \(A\) has globally minimum cardinality.

## Exhaustive search

Enumerate by cardinality, including the empty set. A recursive combination generator visits ordered selections without computing a bit-shift enumeration limit.

```text
for k from 0 while k < incumbent cardinality
    visit each k-element combination of original indexes
    evaluate through the common evaluator
    stop enumerating k if a candidate becomes the incumbent
```

For A/B/C, the empty input passes and the first singleton A fails, so size one is optimal. Increasing cardinality ensures every improving cardinality was examined. An unresolved smaller valid candidate blocks certification. The configurable exact input cap and process/time budgets restrict exploration. [Implementation](../src/algorithms/brute_force/exhaustive_search.c) · [Tests](../tests/algorithms/test_exhaustive.c)

## Single-pass greedy

Traverse the current retained set in original order. Attempt each element once.

```text
for each original index retained at the time of visit
    trial = incumbent without that index
    keep trial exactly when the oracle returns FAIL
```

For A/B/C, removing A succeeds and removing either B or C fails. The pass's invariant preserves FAIL, but the result depends on order. An earlier rejection can become removable after a later accepted deletion. [Implementation](../src/algorithms/greedy/greedy_removal.c) · [Tests](../tests/algorithms/test_greedy.c)

## Iterative greedy

Repeat greedy passes until a pass makes no change, no element remains, or limits stop execution.

```text
repeat
    remember cardinality
    run a greedy pass
until cardinality does not decrease
check each one-element deletion of the result
```

Suppose ABC, AC and C fail. The first pass rejects removing A from ABC, then accepts AC. A later pass discovers C. Every productive pass strictly reduces cardinality. Conclusive negative checks on every final neighbour certify 1-minimality. Individual removals can still miss a smaller combination. [Implementation](../src/algorithms/greedy/iterative_greedy.c) · [Tests](../tests/algorithms/test_greedy.c)

## Partitioning and DDMin

Split retained indexes into \(g\) consecutive, near-equal chunks. The first \(n\bmod g\) chunks receive one extra element. A subset contains one chunk and its complement contains all retained elements outside it.

```text
try the empty subset
g = 2
while size >= 2
    test each chunk, then its complement
    if a subset fails, keep it and reset g to 2
    else if a complement fails, keep it and reduce g by one, with a floor of 2
    else if g equals size, stop
    else double g, capped at size
```

At granularity two, the complements duplicate the subsets and can be omitted. The end case at singleton granularity examines single deletions. The explicit empty check covers the singleton case and a valid empty optimum. OPEN and CLOSE in separate partitions survive their combined reductions. Exact optimality is outside DDMin's guarantee under arbitrary predicates. [Partition implementation](../src/algorithms/divide_and_conquer/partition.c) · [DDMin implementation](../src/algorithms/divide_and_conquer/delta_debugging.c) · [Tests](../tests/algorithms/test_ddmin.c) · [Original research](https://www.st.cs.uni-saarland.de/publications/details/zeller-tse-2002/)

## Recursive backtracking

Each state represents decisions for an original prefix. Exclusion and inclusion give the two successor states. Restore the inclusion bit on return.

```text
visit(next, retained)
    if limits interrupt or incumbent is empty, return
    if next is past the original end
        evaluate leaf if its cardinality can improve the incumbent
        return
    visit(next + 1, retained)
    add next to retained
    visit(next + 1, retained)
    remove next from retained
```

Leaves enumerate every subsequence, so all strictly improving alternatives must be examined or ruled out. For A/B/C, exclude-first traversal can find BC before reaching A. It never infers descendant behaviour from a passing ancestor. [Implementation](../src/algorithms/backtracking/subset_search.c) · [Tests](../tests/algorithms/test_backtracking.c)

## Branch and Bound

Start with a verified greedy incumbent when resources allow. Search from the full original universe. An irrevocably retained prefix of size \(r\) gives lower bound \(r\) for any completion.

```text
incumbent = verified heuristic result, or verified original
visit(next, retained)
    if retained size >= incumbent size
        count one pruned state and return
    if next is past the original end
        evaluate completed subset and update incumbent on FAIL
    else
        visit exclude and include successors, restoring the bit
```

The bound is valid regardless of predicate monotonicity. Once A is the incumbent, a branch already retaining at least one element cannot improve the objective. Only cardinality is certified. Equal-cardinality alternatives may have different byte sizes. [Search](../src/algorithms/branch_and_bound/exact_reduction.c) · [Bound](../src/algorithms/branch_and_bound/search_bounds.c) · [Tests](../tests/algorithms/test_branch_bound.c)

## Hierarchical reduction

The active score is lexicographic \((r,b)\), where \(r\) counts CSV rows or immediate JSON children and \(b\) is the serialised byte length. Every accepted edit lowers this score. Structural validation and the oracle apply after serialisation.

```text
use DDMin on original deletion units
repeat until no decrease
    for CSV, try row deletion and field blanking while preserving column count
    for JSON, visit nodes breadth-first and propose deletions or simpler values
    accept the first improving FAIL, then reparse and restart
```

The JSON editor removes object members and array elements, empties containers and strings, and replaces longer numbers with zero. It emits original key and primitive lexemes with valid structural punctuation. A protected JSON root key survives. For the nested fixture, unrelated members and the noise array can disappear while `outer.trigger` remains true. CSV fields can simplify to an unquoted empty field, or to a quoted empty value at an unterminated one-column record. Termination follows from decrease in a finite ordered score. Local success depends on the offered edits, order and oracle. [Implementation](../src/algorithms/hierarchical/hierarchical_reduction.c) · [Tests](../tests/algorithms/test_hierarchical.c)

## Adaptive reduction

Observe \(P=\text{removed deletion elements}/\text{actual target executions}\). With zero executions the controller records zero for that stage. Up to eight coarse rounds run for large inputs. Two stagnant rounds or a productivity drop greater than half trigger a switch. The finite sequence of later stages is chosen using the remaining candidate size, format, budget and observed average target duration.

```text
try coarse partitions on large states and measure progress
select iterative greedy for small states, otherwise DDMin or structured edits
when eligible, exact-search the original universe if estimated cost fits
apply remaining structured edits once
```

For A/B/C, iterative greedy gives BC. The original universe has only eight subsets, so exact refinement verifies A. On large inputs the controller may omit exact refinement and return a small verified reproducer. The cost estimate assumes prior target timing is representative. Switching has no universal speed or quality guarantee. [Controller](../src/algorithms/hybrid/adaptive_reduction.c) · [Selection](../src/algorithms/hybrid/strategy_selection.c) · [Tests](../tests/algorithms/test_adaptive.c)
