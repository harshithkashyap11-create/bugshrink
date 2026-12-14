#!/bin/sh
set -eu
app=$(realpath "${1:-bin/bugshrink}")
examples=$(realpath "${2:-bin/examples}")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
check() {
    if ! "$@"; then
        printf 'FAILED: %s\n' "$*" >&2
        exit 1
    fi
}
[ -x "$app" ] || { echo 'FAILED: BugShrink executable missing' >&2; exit 1; }
check "$app" --help
check "$app" --version
check "$app" algorithms
printf 'A\nB\nC\n' > "$tmp/original input.txt"
printf 'B\nC\n' > "$tmp/want-greedy"
printf 'A\n' > "$tmp/want-exact"
for algorithm in greedy iterative-greedy ddmin exhaustive backtracking branch-bound adaptive; do
    "$app" reduce "$tmp/original input.txt" --algorithm "$algorithm" --expect-exit 1 \
      --expect-stderr ALT_FAILURE --verify-minimality --output "$tmp/$algorithm" \
      --report "$tmp/$algorithm.json" -- "$examples/03_multiple_failure_patterns" '{input}'
    check "$app" verify "$tmp/$algorithm" --expect-exit 1 -- "$examples/03_multiple_failure_patterns" '{input}'
done
check cmp "$tmp/want-greedy" "$tmp/greedy"
check cmp "$tmp/want-greedy" "$tmp/iterative-greedy"
cp "$examples/03_multiple_failure_patterns" "$tmp/target with spaces"
check "$app" verify "$tmp/original input.txt" --quiet --expect-stderr ALT_FAILURE -- "$tmp/target with spaces" '{input}'
printf 'B\nC\nA\n' > "$tmp/reordered"
check "$app" reduce "$tmp/reordered" --quiet --algorithm greedy --output "$tmp/reordered-result" -- "$tmp/target with spaces" '{input}'
check cmp "$tmp/want-exact" "$tmp/reordered-result"
for algorithm in exhaustive backtracking branch-bound adaptive; do
    check cmp "$tmp/want-exact" "$tmp/$algorithm"
    check grep -q '"global_optimum": true' "$tmp/$algorithm.json"
done
check grep -q '"minimality": "verified"' "$tmp/greedy.json"
"$app" compare "$tmp/original input.txt" --algorithms greedy,exhaustive --expect-exit 1 \
  --report "$tmp/comparison.csv" -- "$examples/03_multiple_failure_patterns" '{input}'
check grep -q '^greedy,' "$tmp/comparison.csv"
printf 'a,b\r\n"x,y","she said ""hi""\nagain"\r\n' > "$tmp/input.csv"
check "$app" inspect "$tmp/input.csv" --format csv
printf 'a,b\nx\n' > "$tmp/bad.csv"
if "$app" inspect "$tmp/bad.csv" --format csv; then echo 'malformed CSV accepted' >&2; exit 1; fi
printf '{"outer":{"noise":[1,2,3],"trigger":true},"meta":"extra"}\n' > "$tmp/input.json"
"$app" reduce "$tmp/input.json" --algorithm hierarchical --expect-exit 1 --expect-stderr NESTED_FAILURE \
  --output "$tmp/reduced.json" -- "$examples/07_hierarchical_json" '{input}'
printf '{"outer":{"trigger":true}}' > "$tmp/want.json"
check cmp "$tmp/want.json" "$tmp/reduced.json"
check "$app" inspect "$tmp/reduced.json"
if "$app" reduce "$tmp/original input.txt" --force --output "$tmp/original input.txt" \
    -- "$examples/03_multiple_failure_patterns" '{input}'; then echo 'overwrote original' >&2; exit 1; fi
ln "$tmp/original input.txt" "$tmp/input-alias"
if "$app" reduce "$tmp/original input.txt" --force --output "$tmp/input-alias" \
    -- "$examples/03_multiple_failure_patterns" '{input}'; then echo 'accepted hardlink alias' >&2; exit 1; fi
if "$app" reduce "$tmp/original input.txt" --max-tests 2 --checkpoint "$tmp/state" --output "$tmp/resumed" \
    -- "$examples/03_multiple_failure_patterns" '{input}'; then echo 'expected incomplete reduction' >&2; exit 1; fi
check "$app" resume "$tmp/state" --max-tests 200
printf 'modified\n' >> "$tmp/original input.txt"
if "$app" resume "$tmp/state" --max-tests 300; then echo 'accepted modified original' >&2; exit 1; fi

check "$app" help
check "$app" version
if "$app" inspect "$tmp/reduced.json" --max-tests 10; then echo 'accepted irrelevant inspect option' >&2; exit 1; fi
if "$app" reduce "$tmp/reduced.json" --expect-exit 1 --expect-timeout --output "$tmp/invalid" \
    -- "$examples/07_hierarchical_json" '{input}'; then echo 'accepted conflicting exit modes' >&2; exit 1; fi
if "$app" verify "$tmp/reduced.json" -- "$examples/07_hierarchical_json"; then echo 'accepted missing placeholder' >&2; exit 1; fi
ln -s "$tmp/original input.txt" "$tmp/symlink-input"
if "$app" reduce "$tmp/original input.txt" --force --output "$tmp/symlink-input" \
    -- "$examples/03_multiple_failure_patterns" '{input}'; then echo 'accepted symlink alias' >&2; exit 1; fi
printf 'previous result\n' > "$tmp/existing"
if "$app" reduce "$tmp/original input.txt" --output "$tmp/existing" \
    -- "$examples/03_multiple_failure_patterns" '{input}'; then echo 'overwrote existing output' >&2; exit 1; fi
check grep -qx 'previous result' "$tmp/existing"
printf 'BAD VERSION\n' > "$tmp/incompatible"
if "$app" resume "$tmp/incompatible"; then echo 'accepted incompatible checkpoint' >&2; exit 1; fi
check "$app" benchmark --quick --trials 1 --quiet --report "$tmp/benchmark.csv"
check grep -q '^alternative-10,1,exhaustive,' "$tmp/benchmark.csv"

printf 'WAIT\nWAIT\nWAIT\n' > "$tmp/interrupt.txt"
"$app" reduce "$tmp/interrupt.txt" --expect-timeout --timeout-ms 250 --quiet \
    --checkpoint "$tmp/interrupted-state" --output "$tmp/interrupted-out" \
    -- "$examples/05_timeout_failure" '{input}' &
reducer=$!
attempt=0
while [ ! -s "$tmp/interrupted-state" ] && kill -0 "$reducer" 2>/dev/null && [ "$attempt" -lt 300 ]; do
    attempt=$((attempt + 1))
    sleep 0.01
done
[ -s "$tmp/interrupted-state" ] || { kill -TERM "$reducer" 2>/dev/null || :; wait "$reducer" || :; exit 1; }
kill -INT "$reducer"
status=0
wait "$reducer" || status=$?
[ "$status" -eq 5 ] || { printf 'Wrong interrupted exit code %s\n' "$status" >&2; exit 1; }
check "$app" resume "$tmp/interrupted-state" --output "$tmp/interrupt-resumed" --quiet
check grep -qx WAIT "$tmp/interrupt-resumed"
[ "$(wc -l < "$tmp/interrupt-resumed")" -eq 1 ]

if "$app" verify examples/08_intermittent_failure/input.txt --quiet --repeat-tests 2 \
    --report "$tmp/flaky.json" -- "$examples/08_intermittent_failure" '{input}' "$tmp/flaky-state"; then
    echo 'accepted conflicting repetitions' >&2
    exit 1
fi
check grep -q '"final_verification": "UNRESOLVED"' "$tmp/flaky.json"
echo 'CLI integration checks passed'
