#!/usr/bin/env bash
set -euo pipefail

simulator=${1:?Usage: bash tests/check-hierarchy.sh /path/to/csim}
test_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)

check() {
    local name=$1 trace=$2 set_bits=$3 ways=$4 l2=$5 expected=$6 actual
    actual=$("$simulator" -s "$set_bits" -E "$ways" -b 2 --l2 "$l2" -t "$trace")
    if [[ "$actual" != "$expected" ]]; then
        printf 'FAIL %s\nExpected:\n%s\nActual:\n%s\n' "$name" "$expected" "$actual" >&2
        return 1
    fi
    printf 'PASS %s\n' "$name"
}

check 'only L1 misses reach L2' "$test_dir/direct.trace" 1 1 1,2,2 'demand_accesses:7
L1 accesses:7 hits:3 misses:4 evictions:2 compulsory:3 capacity:1 conflict:0
L2 accesses:4 hits:1 misses:3 evictions:0 compulsory:3 capacity:0 conflict:0'
check 'conflict at both levels' "$test_dir/conflict.trace" 1 1 1,1,2 'demand_accesses:4
L1 accesses:4 hits:0 misses:4 evictions:3 compulsory:2 capacity:0 conflict:2
L2 accesses:4 hits:0 misses:4 evictions:3 compulsory:2 capacity:0 conflict:2'
check 'capacity at both levels' "$test_dir/capacity.trace" 1 2 1,2,2 'demand_accesses:6
L1 accesses:6 hits:0 misses:6 evictions:2 compulsory:5 capacity:1 conflict:0
L2 accesses:6 hits:0 misses:6 evictions:2 compulsory:5 capacity:1 conflict:0'
check 'read ending at the last byte stays in the warm line' "$test_dir/edge-fit.trace" 1 1 1,2,2 'demand_accesses:2
L1 accesses:2 hits:1 misses:1 evictions:0 compulsory:1 capacity:0 conflict:0
L2 accesses:1 hits:0 misses:1 evictions:0 compulsory:1 capacity:0 conflict:0'
check 'split read sends only the cold line to L2' "$test_dir/edge-split.trace" 1 1 1,2,2 'demand_accesses:2
L1 accesses:3 hits:1 misses:2 evictions:0 compulsory:2 capacity:0 conflict:0
L2 accesses:2 hits:0 misses:2 evictions:0 compulsory:2 capacity:0 conflict:0'
check 'cross-line modify reads all lines before writing' "$test_dir/cross-line.trace" 0 1 1,1,2 'demand_accesses:2
L1 accesses:4 hits:0 misses:4 evictions:3 compulsory:2 capacity:2 conflict:0
L2 accesses:4 hits:2 misses:2 evictions:0 compulsory:2 capacity:0 conflict:0'
check 'instruction-only trace' "$test_dir/instruction-only.trace" 1 1 1,2,2 'demand_accesses:0
L1 accesses:0 hits:0 misses:0 evictions:0 compulsory:0 capacity:0 conflict:0
L2 accesses:0 hits:0 misses:0 evictions:0 compulsory:0 capacity:0 conflict:0'

check '3C history survives hash resize' <(
    for ((block = 0; block < 100; ++block)); do
        printf ' L %x,1\n' "$((block * 4))"
    done
    printf ' L 0,1\n'
) 1 1 1,2,2 'demand_accesses:101
L1 accesses:101 hits:0 misses:101 evictions:99 compulsory:100 capacity:1 conflict:0
L2 accesses:101 hits:0 misses:101 evictions:97 compulsory:100 capacity:1 conflict:0'

if "$simulator" -s 1 -E 1 -b 2 --l2 1,2,3 -t "$test_dir/direct.trace" >/dev/null 2>&1; then
    echo 'FAIL mismatched block sizes must be rejected' >&2
    exit 1
fi
if "$simulator" -s 1 -E 1 -b 2 --l2 1,2,2 -t <(printf ' L ffffffffffffffff,2\n') >/dev/null 2>&1; then
    echo 'FAIL ranges past the address space must be rejected' >&2
    exit 1
fi
printf 'PASS invalid hierarchy inputs\n'
