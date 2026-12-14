# Viva questions

## Problem and correctness

1. **What problem does BugShrink solve?** It finds a smaller order-preserving input that reproduces a selected behaviour of a trusted target.
2. **What is the objective of a deletion algorithm?** Minimise the number of retained removable elements subject to a FAIL oracle result.
3. **Why keep byte size in the report?** Equal element counts can correspond to substantially different byte sizes. Bytes show an additional aspect of reduction.
4. **What is a feasible CSV subset?** An ordered selection of data rows with the exact original header and the required column count.
5. **What is a 1-minimal reproducer?** A failing input whose feasible single-element deletions conclusively do not reproduce the designated failure.
6. **What is a globally minimum reproducer?** A failing input for which no feasible input in the original deletion universe has fewer elements.
7. **How does the demo distinguish these two properties?** B/C is 1-minimal because neither survives alone. A also fails, and the empty input passes.
8. **What can make a black-box predicate non-monotonic?** An additional record can disable a failing branch or cause different validation to run first.
9. **What does UNRESOLVED mean?** The engine lacks a conclusive observation about the designated behaviour for that candidate.
10. **What invariant protects the incumbent?** An accepted candidate strictly improves the objective and must have received FAIL from the common evaluator.

## Strategy and complexity

11. **Why does greedy depend on order?** Each successful deletion changes the input on which all subsequent deletions are tested.
12. **Why repeat greedy passes?** A deletion rejected earlier can become feasible after other elements disappear.
13. **What bounds a single greedy pass?** Each original index is considered at most once. This yields at most \(n\) evaluations.
14. **What bounds iterative greedy?** Every productive pass removes at least one element, and each pass makes at most \(n\) trials.
15. **How does partitioning handle remainders?** It gives the first remainder-number of chunks one additional retained element.
16. **What is a complement in DDMin?** The current retained sequence with the selected chunk omitted.
17. **Why test both subsets and complements?** A small chunk can fail by itself, while dropping one chunk can preserve interactions that span the remaining chunks.
18. **Why avoid testing complements at granularity two?** Each complement equals the other subset in the same partition.
19. **How does DDMin handle a singleton?** It explicitly tries the empty candidate before partitioning.
20. **How does DDMin respond to stagnation?** It increases granularity, capped at the current number of retained elements.
21. **Why does DDMin aim for 1-minimality?** At final granularity each chunk is a singleton, so complements cover single deletions.
22. **Why label DDMin divide-and-conquer-style?** It uses partitions, adjusts them by experiment, and discards verified unnecessary material. Its control flow depends on observed oracle outcomes.
23. **How does exhaustive search enumerate sizes?** A combination generator selects increasing original indexes for each size from zero upward.
24. **How many different subsets exist?** \(2^n\), since each of the \(n\) indexes has an include or exclude choice.
25. **What lets exhaustive search stop after finding a failing singleton?** When the empty candidate was conclusively ruled out, the smallest possible improving cardinality has been examined.
26. **How does backtracking represent a partial decision?** Recursion depth marks the next original index and a mutable bitset records permanent includes in the prefix.
27. **Why restore the inclusion bit?** The caller and later siblings must observe exactly their own earlier prefix decisions.
28. **What is the full state-tree recurrence?** \(T(n)=2T(n-1)+O(1)\) for decision work, before candidate execution costs.
29. **How is the Branch and Bound upper bound obtained?** A greedy run can produce a verified incumbent. The verified original provides the fallback bound.
30. **Why is permanently retained count an admissible lower bound?** Further decisions can only add to those retained indexes.
31. **Why is it safe to prune when the bounds are equal?** The objective seeks a strictly smaller cardinality, and no completion in that branch can be smaller.
32. **Why avoid pruning on an observed PASS of a partial input?** Adding elements may trigger the designated failure, and deleting elements may remove a condition that suppressed it.
33. **How do unresolved exact candidates affect the proof?** An unresolved valid candidate smaller than the incumbent blocks proof of minimum cardinality.
34. **What does hierarchical search change in JSON?** It can remove members and elements, empty strings or containers, or replace a longer numeric lexeme with zero.
35. **What ensures hierarchical termination?** Every accepted transformation decreases retained top-level units or, at the same unit count, lowers byte length.
36. **How is adaptive productivity measured?** Divide removed deletion elements by actual target executions in that stage. Use zero when the denominator is zero.
37. **How does adaptive choose exact refinement?** It estimates cost from original cardinality, repetitions, remaining limits and observed target duration, then applies a twelve-unit ceiling.
38. **Can adaptive or DDMin guarantee speedup?** Performance depends on the predicate, process costs, input structure and limits. The benchmark measures those outcomes for fixed datasets.

## Representation and execution

39. **Why use a packed bitset?** It stores one logical bit per original element and lets each trial reference original positions.
40. **How many bytes store 257 bits?** Thirty-three bytes, excluding the pointer and size metadata.
41. **What makes a vector insertion amortised constant at the end?** Geometric capacity growth spreads allocation and copying over many insertions.
42. **How does the cache handle a hash collision?** It checks length and all candidate bytes before reusing a result.
43. **What prevents caching an unresolved verdict?** The evaluator inserts only conclusive observations when single-trial caching is active.
44. **What parts of classical Dynamic Programming are demonstrated?** Reuse of already observed states. A recurrence combining optimal overlapping subproblems is outside this predicate model.
45. **Why use separate stdout and stderr pipes?** The oracle can identify which channel supplied a signature and drain both streams independently.
46. **How does the runner detect an executable launch failure?** A dedicated close-on-exec pipe carries errno when setup or `execvp` fails.
47. **Why use monotonic time?** Clock adjustments do not move the deadline backwards or forwards.
48. **What keeps timeout descendants from persisting in the usual case?** The runner kills the target process group and reaps adopted children in that group on Linux.
49. **What does a repeated oracle require?** Every repetition must return the same conclusive verdict for cache-free observed stability.
50. **Why reserve process executions for the end?** A fresh final check gives evidence about the candidate independently of any previous cached result.
51. **Which state persists over interruption?** The original identity, configuration, counters, elapsed time, retained bits and verified candidate.
52. **What does resume revisit for exact strategies?** It re-verifies the original and saved candidate, then restarts exploration from the original universe with the incumbent restored.

## Measurement and limits

53. **Why reset the cache between compared algorithms?** Warm answers from a previous algorithm would distort measured process executions and speedup.
54. **Why distinguish BugShrink RSS and target RSS?** They are separate Linux measurements taken for the reducer process and the waited target process.
55. **How is speedup reported?** Baseline wall time divided by the current algorithm's wall time in the same trial.
56. **How do you handle a proven optimum of zero?** Report the absolute gap and leave percentage gap unavailable.
57. **Why measure three trials?** The median describes a typical run and the range exposes observed host scheduling and launch variability.
58. **Where are algorithm bounds verified against an exact reference?** Dedicated C tests use hand-derived predicates and the comparison CSV uses a proven reference optimum where available.
59. **When can an exact run be incomplete despite a verified final input?** The exact-size cap, a process or time budget, or cancellation can prevent complete search.
60. **What is the input model's main scoping limit?** The search space consists of supported deletions or simplifications for text, CSV and JSON. The quality guarantee is relative to that space and the designated oracle.
