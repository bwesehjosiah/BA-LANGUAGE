#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TMP="${TMPDIR:-/tmp}/bal-benchmark-$$"
trap 'rm -f "$TMP" "$TMP.bal.out" "$TMP.py.out"' EXIT HUP INT TERM
CC="${CC:-cc}"
PYTHON="${PYTHON:-python3}"
EXPECTED=4999950000

elapsed_seconds() {
    awk -v ns="$1" 'BEGIN { printf "%.3f s", ns / 1000000000 }'
}

check_result() {
    actual=$(tail -n 1 "$1")
    awk -v actual="$actual" -v expected="$EXPECTED" 'BEGIN { if ((actual + 0) != expected) exit 1 }'
}

run_timed() {
    label=$1
    output=$2
    shift 2
    start=$(date +%s%N)
    "$@" > "$output"
    end=$(date +%s%N)
    elapsed=$((end - start))
    printf '%s: %s\n' "$label" "$(elapsed_seconds "$elapsed")"
}

printf '%s\n' 'Building BAL benchmark runner...'
"$CC" -std=c11 -O2 -DNDEBUG "$ROOT/compiler/main.c" -o "$TMP"

printf '%s\n' 'Running BAL workload...'
run_timed 'BAL execution' "$TMP.bal.out" "$TMP" "$ROOT/benchmarks/numeric_loop.bal"
check_result "$TMP.bal.out"

if command -v "$PYTHON" >/dev/null 2>&1; then
    printf '%s\n' 'Running Python 3 workload...'
    run_timed 'Python 3 execution' "$TMP.py.out" "$PYTHON" "$ROOT/benchmarks/numeric_loop.py"
    check_result "$TMP.py.out"
else
    printf '%s\n' 'Python 3 not installed; skipped Python comparison.'
fi

printf '%s\n' 'Benchmark workloads produced matching numeric results.'
printf '%s\n' 'Repeat several times and compare medians; close background workloads for fair results.'
