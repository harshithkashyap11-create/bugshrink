#!/bin/sh
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
mkdir -p output
scratch=$(mktemp -d "$root/output/demo.XXXXXX")
trap 'rm -rf "$scratch"' EXIT HUP INT TERM
app=./bin/bugshrink
targets=./bin/examples

demo() {
    name=$1
    algorithm=$2
    example=$3
    extension=$4
    signature=$5
    result="$scratch/$name.$extension"
    input="examples/$example/input.$extension"
    exe="$targets/$example"
    printf '\n=== %s ===\n' "$name"
    "$app" algorithms | awk -v alg="$algorithm" '$1 == alg {getline; print "Implementation " $1; exit}'
    printf '\nOriginal input\n'
    cat "$input"
    status=0
    "$exe" "$input" || status=$?
    if [ "$status" -ne 1 ]; then printf 'Expected fixture exit 1, got %s\n' "$status" >&2; exit 1; fi
    "$app" verify "$input" --expect-exit 1 --expect-stderr "$signature" -- "$exe" '{input}'
    "$app" reduce "$input" --algorithm "$algorithm" --verify-minimality --verbose \
        --expect-exit 1 --expect-stderr "$signature" --output "$result" \
        --report "$scratch/$name.report.json" -- "$exe" '{input}'
    printf '\nReduced input\n'
    cat "$result"
    printf '\n'
    "$app" verify "$result" --format "$([ "$extension" = txt ] && printf text || printf '%s' "$extension")" \
        --expect-exit 1 --expect-stderr "$signature" --quiet -- "$exe" '{input}'
}

comparison() {
    printf '\n=== Minimal versus minimum ===\n'
    printf 'The same ALT_FAILURE can be triggered by A or by B with C.\n'
    printf 'Greedy removes A first and cannot remove either remaining element.\n'
    printf 'Exhaustive search rejects the empty subset and verifies the singleton A.\n'
    "$app" compare examples/03_multiple_failure_patterns/input.txt \
        --algorithms greedy,ddmin,exhaustive,backtracking,branch-bound,adaptive \
        --expect-exit 1 --expect-stderr ALT_FAILURE --verify-minimality \
        --report "$scratch/comparison.csv" -- "$targets/03_multiple_failure_patterns" '{input}'
    cat "$scratch/comparison.csv"
}

examples() {
    demo inventory ddmin 01_single_record_failure csv INVALID_QUANTITY
    demo quoted-csv hierarchical 04_structured_csv csv QUOTED_RECORD_FAILURE
    "$app" reduce examples/05_timeout_failure/input.txt --expect-timeout --timeout-ms 30 \
        --output "$scratch/timeout.txt" -- "$targets/05_timeout_failure" '{input}'
    "$app" reduce examples/06_custom_oracle/input.txt --oracle "$targets/06_oracle" \
        --output "$scratch/custom.txt" -- "$targets/06_custom_oracle" '{input}'
    status=0
    "$app" verify examples/08_intermittent_failure/input.txt --repeat-tests 2 --expect-exit 1 \
        -- "$targets/08_intermittent_failure" '{input}' "$scratch/intermittence" || status=$?
    [ "$status" -eq 3 ] || { printf 'Expected an unresolved intermittent failure\n' >&2; exit 1; }
    printf '[ OK ] Conflicting trials correctly returned UNRESOLVED\n'
}

run() {
    case "$1" in
        greedy|exhaustive|backtracking|branch-bound)
            demo "$1" "$1" 03_multiple_failure_patterns txt ALT_FAILURE ;;
        ddmin|adaptive)
            demo "$1" "$1" 02_interacting_records txt RECORD_CONFLICT ;;
        hierarchical)
            demo hierarchical hierarchical 07_hierarchical_json json NESTED_FAILURE ;;
        comparison) comparison ;;
        examples) examples ;;
        *) printf 'Unknown demonstration %s\n' "$1" >&2; exit 2 ;;
    esac
}

if [ "$#" -gt 0 ]; then
    for name do run "$name"; done
else
    for name in greedy ddmin exhaustive backtracking branch-bound hierarchical adaptive comparison examples; do run "$name"; done
fi
