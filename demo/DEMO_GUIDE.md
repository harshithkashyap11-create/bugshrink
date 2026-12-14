# Faculty demonstration

Run `make demo-all` from the project root. The script compiles all eight fixtures, prints inputs and algorithm source paths, and runs independent verification after each featured reduction. Its scratch files are removed on exit.

| Command | What to show |
|---|---|
| `make demo-greedy` | The first successful deletion removes A. B and C then each become indispensable under single deletion. |
| `make demo-ddmin` | OPEN and CLOSE survive partition and complement tests despite intervening records. |
| `make demo-exhaustive` | The empty candidate passes. The first singleton A reproduces the failure. |
| `make demo-backtracking` | The recursive include/exclude tree finds A while preserving the original order. |
| `make demo-branch-bound` | A verified greedy incumbent bounds the search. Pruned states cannot improve it. |
| `make demo-hierarchical` | JSON remains valid as unrelated members and nested values disappear. |
| `make demo-adaptive` | Verbose output shows selected strategies, switching reasons and measured productivity. |
| `make demo-comparison` | CSV records comparable metrics for six runs from the same input and oracle. |

During the comparison, point out that the two-line B/C result is 1-minimal. The one-line A result is minimum because no zero-line candidate reproduces the same failure. The head-to-head test uses the same exit code and stderr signature for every run.

The complete demonstration also exercises the inventory CSV, quoted CSV with a multiline field, expected timeout, custom oracle and intermittent target.
