# Example targets

Run `make examples` from the project root. Each target also builds directly with `cc -std=c17 PATH/target.c -o target`. The custom oracle has its own `oracle.c`.

| Directory | Designated failure and example outcome |
|---|---|
| [01_single_record_failure](01_single_record_failure/) | An inventory record has negative quantity. Exit 1 and stderr `INVALID_QUANTITY` distinguish it from malformed inventory, which also exits 1. |
| [02_interacting_records](02_interacting_records/) | The coexistence of OPEN and CLOSE yields exit 1 and `RECORD_CONFLICT`. Either record alone returns 0. |
| [03_multiple_failure_patterns](03_multiple_failure_patterns/) | A, or B and C together, yields exit 1 and `ALT_FAILURE`. Greedy finds B/C and exhaustive finds A. |
| [04_structured_csv](04_structured_csv/) | The quoted second-column value `trigger,quoted` yields exit 1 and `QUOTED_RECORD_FAILURE`. Malformed CSV produces `INVALID_FILE_FORMAT`. |
| [05_timeout_failure](05_timeout_failure/) | A WAIT record causes a two-second delay. With an explicit 30 ms per-process timeout the oracle recognises the delay as failure. |
| [06_custom_oracle](06_custom_oracle/) | RECONCILE writes unequal expected and actual values. The target exits 0. The oracle executable returns 1 when those values differ. |
| [07_hierarchical_json](07_hierarchical_json/) | Boolean true at the fixture's `outer.trigger` path causes exit 1 and `NESTED_FAILURE`. BugShrink validates the JSON before invoking the fixture. |
| [08_intermittent_failure](08_intermittent_failure/) | A local state file makes FLAKY alternate between exit 1 and 0. Two trials on fresh state give UNRESOLVED. |

Run every invocation with `make demo-all`, or use these independent commands. Choose unused output paths.

```sh
./bin/bugshrink reduce examples/01_single_record_failure/input.csv --output inventory.csv \
  --expect-exit 1 --expect-stderr INVALID_QUANTITY -- ./bin/examples/01_single_record_failure '{input}'
./bin/bugshrink reduce examples/02_interacting_records/input.txt --output interacting.txt \
  --expect-stderr RECORD_CONFLICT -- ./bin/examples/02_interacting_records '{input}'
./bin/bugshrink reduce examples/03_multiple_failure_patterns/input.txt --output alternative.txt \
  --algorithm exhaustive --expect-stderr ALT_FAILURE -- ./bin/examples/03_multiple_failure_patterns '{input}'
./bin/bugshrink reduce examples/04_structured_csv/input.csv --output quoted.csv \
  --algorithm hierarchical --expect-stderr QUOTED_RECORD_FAILURE -- ./bin/examples/04_structured_csv '{input}'
./bin/bugshrink reduce examples/05_timeout_failure/input.txt --output timeout.txt \
  --expect-timeout --timeout-ms 30 -- ./bin/examples/05_timeout_failure '{input}'
./bin/bugshrink reduce examples/06_custom_oracle/input.txt --output custom.txt \
  --oracle ./bin/examples/06_oracle -- ./bin/examples/06_custom_oracle '{input}'
./bin/bugshrink reduce examples/07_hierarchical_json/input.json --output nested.json \
  --algorithm hierarchical --expect-stderr NESTED_FAILURE -- ./bin/examples/07_hierarchical_json '{input}'
state=$(mktemp)
./bin/bugshrink verify examples/08_intermittent_failure/input.txt --repeat-tests 2 \
  --expect-exit 1 -- ./bin/examples/08_intermittent_failure '{input}' "$state"
rm -f "$state"
```
