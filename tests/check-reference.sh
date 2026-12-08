#!/usr/bin/env bash
set -euo pipefail

simulator=${1:?Usage: bash tests/check-reference.sh /path/to/csim-ref}
simulator=$(cd -- "$(dirname -- "$simulator")" && pwd)/$(basename -- "$simulator")
test_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
run_dir=$(mktemp -d)
trap 'rm -f "$run_dir/.csim_results"; rmdir "$run_dir"' EXIT
cd -- "$run_dir"

check() {
    local trace=$1 sets=$2 ways=$3 block=$4 expected=$5 actual
    actual=$("$simulator" -s "$sets" -E "$ways" -b "$block" -t "$test_dir/$trace")
    if [[ "$actual" != "$expected" ]]; then
        printf 'FAIL %s: expected %s, got %s\n' "$trace" "$expected" "$actual" >&2
        return 1
    fi
    printf 'PASS %s: %s\n' "$trace" "$actual"
}

check direct.trace 1 1 2 'hits:3 misses:4 evictions:2'
check conflict.trace 1 1 2 'hits:0 misses:4 evictions:3'
check lru.trace 1 2 2 'hits:2 misses:4 evictions:2'
check capacity.trace 1 2 2 'hits:0 misses:6 evictions:2'
check instruction-only.trace 1 1 2 'hits:0 misses:0 evictions:0'
