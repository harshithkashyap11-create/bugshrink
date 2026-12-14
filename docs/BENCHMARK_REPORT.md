# Benchmark report

## Setup

Measured on Fedora Linux 44 x86-64, kernel `7.3.4-200.fc44.x86_64`, with an Intel Core i5-1235U and 12 logical CPUs. BugShrink was built with GCC 16.2.1 at `-O2 -g`. The host used ordinary scheduler settings without CPU pinning. Millisecond timings include candidate construction, target startup, I/O, and independent baseline and final verification.

The [dataset generator](../benchmarks/dataset_generator.c) uses seed `0x42c0ffee` for text noise. The eight datasets cover one triggering record, interacting records, alternate failure patterns, a non-monotonic predicate, CSV, nested JSON and a designated timeout. The synthetic text sizes are 10, 100, 1,000 and 10,000 removable elements.

The [benchmark runner](../benchmarks/benchmark_runner.c) starts each algorithm from the same input with the same oracle and a fresh cache. Each dataset and algorithm pair ran three trials. Greedy is the per-trial speedup baseline except on the timeout fixture, where DDMin is the first method and baseline. The standard suite permits 1,200 launches for the small exact comparisons and 128 launches for the other datasets. It uses one observation per oracle call, a 20-element exact cap, cache enabled, and a 1,000 ms per-process timeout except for the designated 25 ms timeout case. Per-run duration is unlimited. Iterative greedy performs its normal minimality check.

```sh
make benchmark
./bin/bugshrink benchmark --quick --trials 3 --max-tests 0 \
  --report benchmarks/results/unlimited.csv --force
```

## Standard suite

The table summarises all 99 trials. Launch and final-element counts are consistent across each group of three. Wall times are rounded to milliseconds with three decimal places. The raw CSV includes reduction percentages, measured RSS, optimality gaps and per-trial speedups. [Raw standard-suite CSV](../benchmarks/results/benchmark.csv)

| Dataset | Algorithm | Final elements | Launches | Median ms | Min–max ms | Final verified | Budget-limited trials |
|---|---|---:|---:|---:|---:|---:|---:|
| alternative-10 | greedy | 2 | 12 | 37.035 | 22.358–42.449 | 3/3 | 0 |
| alternative-10 | iterative-greedy | 2 | 14 | 57.150 | 18.907–71.700 | 3/3 | 0 |
| alternative-10 | ddmin | 1 | 7 | 22.762 | 14.358–32.056 | 3/3 | 0 |
| alternative-10 | exhaustive | 1 | 4 | 12.891 | 11.790–19.391 | 3/3 | 0 |
| alternative-10 | backtracking | 1 | 388 | 893.855 | 878.740–975.258 | 3/3 | 0 |
| alternative-10 | branch-bound | 1 | 23 | 46.178 | 44.973–71.551 | 3/3 | 0 |
| alternative-10 | adaptive | 1 | 16 | 44.813 | 25.039–48.832 | 3/3 | 0 |
| nonmonotonic-10 | greedy | 2 | 12 | 26.641 | 21.617–29.511 | 3/3 | 0 |
| nonmonotonic-10 | iterative-greedy | 2 | 14 | 30.925 | 29.359–40.417 | 3/3 | 0 |
| nonmonotonic-10 | ddmin | 2 | 13 | 34.254 | 22.589–45.182 | 3/3 | 0 |
| nonmonotonic-10 | exhaustive | 1 | 4 | 5.402 | 4.390–12.700 | 3/3 | 0 |
| nonmonotonic-10 | backtracking | 1 | 197 | 373.212 | 353.619–455.941 | 3/3 | 0 |
| nonmonotonic-10 | branch-bound | 1 | 23 | 74.463 | 64.292–85.597 | 3/3 | 0 |
| nonmonotonic-10 | adaptive | 1 | 16 | 31.948 | 25.905–42.108 | 3/3 | 0 |
| single-100 | greedy | 1 | 102 | 260.691 | 228.914–277.163 | 3/3 | 0 |
| single-100 | ddmin | 1 | 11 | 49.065 | 33.965–50.288 | 3/3 | 0 |
| single-100 | adaptive | 1 | 31 | 97.937 | 92.776–109.746 | 3/3 | 0 |
| interacting-1000 | greedy | 874 | 128 | 337.092 | 251.585–464.902 | 3/3 | 3 |
| interacting-1000 | ddmin | 2 | 69 | 185.726 | 92.446–202.379 | 3/3 | 0 |
| interacting-1000 | adaptive | 2 | 77 | 183.068 | 149.932–220.476 | 3/3 | 0 |
| single-10000 | greedy | 9874 | 128 | 474.842 | 459.940–502.576 | 3/3 | 3 |
| single-10000 | ddmin | 1 | 18 | 43.405 | 40.222–85.879 | 3/3 | 0 |
| single-10000 | adaptive | 1 | 18 | 55.048 | 37.004–70.182 | 3/3 | 0 |
| csv-100 | greedy | 1 | 102 | 233.910 | 229.491–337.281 | 3/3 | 0 |
| csv-100 | ddmin | 1 | 11 | 32.879 | 25.306–36.608 | 3/3 | 0 |
| csv-100 | hierarchical | 1 | 13 | 22.912 | 22.447–37.373 | 3/3 | 0 |
| csv-100 | adaptive | 1 | 33 | 95.654 | 80.169–134.858 | 3/3 | 0 |
| nested-json | greedy | 1 | 5 | 9.546 | 8.857–13.684 | 3/3 | 0 |
| nested-json | ddmin | 1 | 6 | 8.127 | 7.292–13.349 | 3/3 | 0 |
| nested-json | hierarchical | 1 | 8 | 25.245 | 5.885–26.415 | 3/3 | 0 |
| nested-json | adaptive | 1 | 8 | 12.063 | 10.099–14.700 | 3/3 | 0 |
| timeout-10 | ddmin | 1 | 8 | 160.984 | 157.568–163.873 | 3/3 | 0 |
| timeout-10 | adaptive | 1 | 13 | 287.559 | 282.903–291.794 | 3/3 | 0 |

## Launch-budget control

The alternative-pattern dataset was repeated with `--max-tests 0`. The exact-input cap and per-process timeout remained in force. The capped and uncapped trials reached the same element counts and used the same number of launches. Every standard alternative-pattern run had finished within its 1,200-launch allowance. [Raw uncapped-control CSV](../benchmarks/results/unlimited.csv)

| Dataset | Algorithm | Final elements | Launches | Median ms | Min–max ms | Final verified | Budget-limited trials |
|---|---|---:|---:|---:|---:|---:|---:|
| alternative-10 | greedy | 2 | 12 | 19.390 | 16.541–27.731 | 3/3 | 0 |
| alternative-10 | iterative-greedy | 2 | 14 | 35.301 | 10.228–38.909 | 3/3 | 0 |
| alternative-10 | ddmin | 1 | 7 | 23.998 | 4.153–40.181 | 3/3 | 0 |
| alternative-10 | exhaustive | 1 | 4 | 7.179 | 2.425–7.671 | 3/3 | 0 |
| alternative-10 | backtracking | 1 | 388 | 983.926 | 754.442–994.523 | 3/3 | 0 |
| alternative-10 | branch-bound | 1 | 23 | 42.901 | 41.524–73.893 | 3/3 | 0 |
| alternative-10 | adaptive | 1 | 16 | 28.586 | 20.060–47.297 | 3/3 | 0 |

## Conclusions

- The exact methods agreed on a one-element optimum in both ten-element datasets. Greedy and iterative greedy left two elements in both, one above the certified optimum, a 100% cardinality gap. DDMin reached one element for the alternative predicate and two for the non-monotonic predicate. Adaptive reached one element in both.
- Branch and Bound used 23 launches on each ten-element dataset. Backtracking used 388 on the alternative predicate and 197 on the non-monotonic predicate. The narrower traversal helped in these workloads. Increasing-cardinality exhaustive search used four launches in each, including initial and final verification, because it encountered a failing singleton early.
- Under the 128-launch budget, greedy retained 874 of the 1,000 interacting records and 9,874 of the 10,000 single-trigger records. Both candidates reproduced the failure independently. DDMin and adaptive found two and one elements, respectively, within that same limit.
- CSV and JSON runs can have equal root-level counts and different byte counts. Hierarchical editing additionally removed field content and nested data while preserving the designated failures.
- The timeout dataset charges the configured wait on every timeout-producing execution. DDMin used eight launches and adaptive used thirteen. Launch counts show work done and the measured wall times also reflect how many candidates hit the timeout.
- These are short host-specific trials with synthetic targets. Time ranges overlap for several strategies and process startup contributes materially. The benchmarks support dataset-specific comparisons of quality and cost.
