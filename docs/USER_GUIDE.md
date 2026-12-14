# User guide

## Commands

| Command | Result |
|---|---|
| `reduce INPUT [options] -- PROGRAM ARGS` | Searches for a reproducer, writes reduced input and optionally emits a JSON report |
| `verify INPUT [options] -- PROGRAM ARGS` | Runs the oracle against the supplied input, optionally emitting a JSON report |
| `compare INPUT --algorithms LIST [options] -- PROGRAM ARGS` | Runs each strategy from the same input with independent state and cache. Prints CSV or writes it to `--report` |
| `benchmark [--report CSV] [--trials N]` | Runs deterministic built-in datasets. `--quick` selects the small alternative-pattern dataset |
| `inspect INPUT [--format FORMAT]` | Validates the file and reports its bytes and removable-element count |
| `resume CHECKPOINT [options]` | Validates stored state and resumes work |
| `algorithms`, `help`, `version` | Lists implementation paths, CLI usage or version |

Supply at least one complete target argument `'{input}'` after `--`. Each occurrence becomes the path of the candidate inside a private directory. Arguments with spaces work when passed as separate shell-quoted arguments. The target receives EOF on stdin. Redirected output is captured within the configured limit.

The default format follows lowercase `.csv` and `.json` extensions, with text used otherwise. Override it with `--format text|csv|json`. The default algorithm is `ddmin`. Set `--algorithm` to one of the registry names. `--output` defaults to `bugshrink-reduced.txt`, `.csv` or `.json`. The original file and aliased destinations are protected. Use `--force` to replace existing destinations you intend to overwrite. Report and candidate writes are individually atomic on the destination filesystem.

## Input units

- Text uses lines, including empty lines and a final unterminated line. LF and CRLF bytes are preserved.
- Nonempty CSV uses one protected header record, followed by removable records. Records use commas and contain the same number of columns as the header. Quoted fields can contain delimiters and newlines. A quoted quote uses a doubled quote. Record terminators can be LF or CRLF. Empty fields and a header-only result are supported. An empty original CSV is valid and contains zero records.
- JSON supports objects, arrays, strings with JSON escapes and valid UTF-8, decimal JSON numbers with optional exponents, booleans and null. Surrogate escapes must form pairs. Nesting is capped at 256 levels below the root. Member names may repeat and retain their order. Deletion algorithms treat immediate root children as removable elements. A primitive root has zero deletion units. Hierarchical mode additionally visits nested members and values. `--keep-json-key KEY` requires a root object with at least one member matching the decoded key. Its value remains eligible for simplification.

## Select a failure

Use `--expect-exit 0..255`, `--expect-signal 1..64`, or `--expect-timeout` to select a process outcome. Exit, signal and timeout are mutually exclusive. `--expect-stdout` and `--expect-stderr` require literal substrings in the respective streams. Multiple required conditions are conjunctive. The default is exit 1 when no failure selector is provided. With a signature alone the process must exit and the signature must be present.

An unrelated nonzero exit, signal, launch failure, unexpected timeout or required signature missing from truncated capture yields `UNRESOLVED`. An ordinary exit 0 lacking the required signature or status yields `PASS`. `--repeat-tests N` requires unanimity, treats mixed results as unresolved, and disables cross-candidate caching for that run. `--no-cache` also disables caching.

### Custom oracle contract

```text
ORACLE CANDIDATE STATUS CODE STDOUT_FILE STDERR_FILE STDOUT_TRUNCATED STDERR_TRUNCATED
```

`STATUS` is `exit`, `signal`, or `timeout`. `CODE` is the numeric exit code, signal or zero for timeout. Captured streams are binary files. The truncation flags are `0` or `1`. The oracle exits 0 for PASS, 1 for FAIL, or any other code for UNRESOLVED. With built-in selectors, the oracle runs only after they match. Custom-oracle and target launches share a budget. Use a trusted executable with stable behaviour.

## Budgets and resuming

`--timeout-ms` limits each target or oracle process. `--max-tests` caps total launches, counting baseline checks, repetitions, custom oracles and final verification. The engine reserves enough launches for a fresh final check when feasible. `--max-duration-sec` applies to elapsed reduction time, including resumed time, and caps the time available to a live child. A session deadline is distinct from an expected per-process timeout. `--memory-mib` and `--cpu-sec` set inherited soft limits for children. `--capture-limit` caps the stored bytes per stream while the pipe continues to drain.

```sh
./bin/bugshrink reduce example.txt --checkpoint progress.chk --max-tests 100 \
  --output reduced.txt -- PROGRAM '{input}'

./bin/bugshrink resume progress.chk --max-tests 400 --report resumed.json
```

Resume from the original working directory. The checkpoint includes the original and best bytes, configuration, counters, elapsed time and retained bits. Keep the original input, target, and relevant environment available. The replacement budgets are cumulative totals. Baseline and saved-candidate reverification both consume budget. Deletion algorithms restart from the saved incumbent. Exact strategies traverse the original universe again. Structured mode begins from the saved edited document. The in-memory cache is rebuilt. Resume can replace an output that still matches the saved candidate. Supply `--output` or `--report` for new destinations, or use `--force` for an existing report that you intend to replace.

Ctrl+C and SIGTERM request cancellation. A verified candidate already in memory can be saved, even when the independent final check is skipped. Final-verification status appears in the summary and report. Checkpoints embed the input, reproducer and target arguments, so store them with the same care as those materials.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Requested operation completed. For reduction or verification, the independent candidate run reproduced the designated failure |
| 2 | Invalid command, configuration, input, destination or checkpoint |
| 3 | Original, saved or final candidate failed to reproduce the designated failure conclusively |
| 4 | I/O or internal error |
| 5 | Cancelled or limited by an execution, time or exact-input-size budget. Check the independent final verdict and the saved output |

Benchmark reports include budget-limited trials as measurements. A completed benchmark returns zero after writing the report. In CSV, empty reference and gap fields indicate that the measurement is unavailable. A proven zero optimum has an absolute gap and leaves the percentage field blank.
