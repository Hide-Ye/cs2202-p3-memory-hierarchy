#!/usr/bin/env bash
set -euo pipefail
sim=./build/csim
run() { "$sim" -s 1 -E 1 -b 2 --l2 1,2,2 --victim "$1" -t "$2"; }
diff <(run 0 tests/conflict.trace) <("$sim" -s 1 -E 1 -b 2 --l2 1,2,2 -t tests/conflict.trace)
out=$(run 1 tests/conflict.trace)
grep -qx 'VC queries:4 hits:2 compulsory:0 capacity:0 conflict:2' <<< "$out"
grep -qx 'L2 accesses:2 hits:0 misses:2 evictions:0 compulsory:2 capacity:0 conflict:0' <<< "$out"
# Three colliding blocks overflow a single victim slot, but fit in two.
for entries in 1 2; do
    out=$(run "$entries" <(printf ' L 0,1\n L 8,1\n L 10,1\n L 0,1\n'))
    hits=$((entries - 1))
    grep -qx "VC queries:4 hits:$hits compulsory:0 capacity:$hits conflict:0" <<< "$out"
done
# After A B C A D, swapping A back leaves B oldest. D evicts B, while C survives.
for probe in 8 10; do
    out=$(run 2 <(printf ' L 0,1\n L 8,1\n L 10,1\n L 0,1\n L 18,1\n L %s,1\n' "$probe"))
    expected=1
    if [[ $probe == 10 ]]; then expected=2; fi
    grep -q "^VC queries:6 hits:$expected " <<< "$out"
done
echo 'PASS victim disabled, swap, LRU overflow and per-type hits'
