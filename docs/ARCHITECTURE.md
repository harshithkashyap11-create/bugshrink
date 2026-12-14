# Architecture

```text
CLI -> input model -> algorithm registry -> reduction context
                                       |
                                       v
                                candidate evaluator
                  validate -> cache -> budget -> temporary input
                                       |
                                       v
                               process runner -> failure oracle
                                       |
                                       v
                        verified incumbent -> final check -> reports
```

## Representation and ownership

[`Input`](../src/core/input_model.c) borrows an original byte buffer owned by its caller. Text lines and CSV records reference contiguous byte spans. The CSV header is handled as a structural span. The JSON parser owns a tree of nodes and vectors of child pointers. Nodes borrow token byte ranges and have parent pointers. Hierarchical edits use a new serialisation and reparse it after acceptance, so a separate deep clone is unnecessary.

The reduction context owns the best serialisation, packed retained bitset, cache and private execution workspace. The bitset records original element identities. Algorithms use independent trial bitsets. After an accepted structured edit, the byte serialisation is authoritative and the saved bitset refers to the last deletion-only state. [Core model](../src/core/input_model.c) · [Data structures](../src/data_structures/)

## Evaluation and execution

The evaluator checks cancellation and duration, validates structure, queries its run-local cache and reserves final verification budget before writing a candidate. Cache entries use a 64-bit FNV-1a hash with full byte comparison. Conclusive one-trial observations are eligible for caching. The cache stores up to approximately 64 MiB of entries plus bucket pointers. Accepted candidates strictly improve the selected objective. [Evaluator](../src/core/candidate_evaluator.c) · [Hash table](../src/data_structures/hash_table.c)

The runner uses `fork`, `execvp` and an argument array. Three CLOEXEC pipes carry stdout, stderr and launch errors. Nonblocking reads and `poll` drain both captured streams even after reaching their cap. The target executes in a dedicated process group. Timeouts and interruptions terminate the group. Linux child subreaping lets BugShrink collect orphaned members of that group. Linux `wait4` supplies the main child’s peak RSS and process status. [Runner](../src/execution/process_runner.c)

The oracle maps process status and signatures to PASS, FAIL or UNRESOLVED. Independent baseline and final checks bypass cache lookup. An optional local custom oracle receives the candidate path, status, code and captured stream paths. Each run uses an owner-only `mkdtemp` directory. Child execution inherits the environment and working directory, subject to documented process limits. [Oracle](../src/oracle/failure_oracle.c)

## Checkpoints and evidence

The versioned checkpoint uses decimal counters and hexadecimal byte fields. A temporary file in the destination directory is written and synced before atomic publication. Resume validates the stored working directory, original bytes, packed-bit length and the saved candidate. It reconstructs deletion-only bytes before attempting to execute them. [Checkpoint manager](../src/optimization/checkpoint_manager.c)

Only an independently verified final candidate can receive a proven optimum or verified minimality claim in a report. Minimality tests one top-level deletion at a time. Exact search records unresolved improving cardinalities and rules out optimality when an unresolved feasible candidate could be smaller. [Minimality checker](../src/core/minimality_checker.c) · [Exact-search policy](../src/core/algorithm_registry.c)

## Execution boundary

Use trusted programs. The process group and resource limits provide lifecycle and resource controls. Children retain filesystem and network access allowed by the host. Programs that intentionally create a new session or process group can escape group cleanup.
