# BugShrink 1.0.0

**Less input. Same failure. Faster debugging.**

BugShrink is an offline C17 command-line reducer for trusted Linux programs. It verifies a designated failure on the original input, searches for smaller inputs that reproduce it, and independently verifies the best candidate before reporting the result. This project demonstrates Design and Analysis of Algorithms through a working black-box debugging tool.

For an ordered input of \(n\) removable elements, deletion algorithms minimise retained cardinality under the designated failure predicate. Greedy and DDMin can find small or 1-minimal results. Exhaustive search, backtracking and Branch and Bound can certify a global deletion optimum when every smaller feasible alternative is conclusively ruled out. Structured reduction also simplifies CSV fields and JSON values.

## Build and run

```sh
make
make test
make sanitize
make valgrind
make demo              # Open the interactive menu
make benchmark
```

Use GNU Make and GCC or Clang on Linux. `make` produces `bin/bugshrink`. `make debug` produces a separate binary with full debug symbols. `make install` installs to `~/.local/bin` by default. Set `PREFIX`, `BINDIR` or `DESTDIR` for another location. Use `make uninstall` to remove the installed copy. `make sanitize` prefers Clang when it is installed. Set `SANITIZER_CC=gcc` on a host with GCC's sanitizer runtimes.

```sh
make examples

./bin/bugshrink reduce examples/01_single_record_failure/input.csv \
  --algorithm ddmin --expect-exit 1 --expect-stderr INVALID_QUANTITY \
  --verify-minimality --output reduced.csv --report reduction.json \
  -- ./bin/examples/01_single_record_failure '{input}'

./bin/bugshrink verify reduced.csv --expect-exit 1 --expect-stderr INVALID_QUANTITY \
  -- ./bin/examples/01_single_record_failure '{input}'

./bin/bugshrink algorithms
```

The inventory example reduces three removable records to one, preserving both the CSV header and the `INVALID_QUANTITY` error. The report includes the result of the final independent execution.

```text
Elements            3 -> 1 (66.67% removed)
Deletion minimality verified
[ OK ] Final failure verification passed
```

## Project layout

| Path | Contents |
|---|---|
| [include/bugshrink](include/bugshrink/) | Shared data types and function declarations |
| [src/algorithms](src/algorithms/) | Dedicated source files for each reduction strategy |
| [src](src/) | CLI, parsers, evaluator, runner, oracle, cache, budgets and reports |
| [tests](tests/) | C correctness and process tests plus command-line integration |
| [examples](examples/README.md) | Eight independently buildable C fixtures |
| [demo](demo/DEMO_GUIDE.md) | Complete and individually runnable faculty demonstrations |
| [benchmarks](benchmarks/) | Benchmark driver and seeded dataset generator |
| [docs](docs/) | User guide, analysis, measured benchmarks and viva questions |

For configuration, input grammar and exit codes, see the [user guide](docs/USER_GUIDE.md). For exactness, execution boundaries and scalability, see the [limitations](docs/LIMITATIONS.md). For academic assessment, see the [syllabus mapping](SYLLABUS_MAP.md).

DDMin follows the partition-based minimisation procedure described by Andreas Zeller and Ralf Hildebrandt in 2002. [Simplifying and Isolating Failure-Inducing Input](https://www.st.cs.uni-saarland.de/publications/details/zeller-tse-2002/)
