#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
simulator="$root/build/csim"
valgrind=${VALGRIND:-valgrind}
scratch=$(mktemp -d)
trap 'rm -f "$scratch/probe" "$scratch/raw" "$scratch/trace" "$scratch/cg.out"; rmdir "$scratch"' EXIT

printf 'case,sim_demand_ops,cg_data_refs,sim_l1_misses,cg_d1_misses,sim_l2_misses,cg_ll_data_misses\n'
compare() {
    local name=$1 define=$2 l2=$3 ll=$4 expected=$5 trace_output cg_output counts
    "${CC:-cc}" -nostdlib -static -fno-pie -no-pie "-D$define" "$root/tests/cachegrind-probe.S" -o "$scratch/probe"
    "$valgrind" --quiet --tool=lackey --trace-mem=yes --log-file="$scratch/raw" "$scratch/probe"
    "$valgrind" --quiet --tool=cachegrind --cache-sim=yes --I1=128,1,64 --D1=128,1,64 \
        --LL="$ll" --cachegrind-out-file="$scratch/cg.out" "$scratch/probe"

    grep -E '^(I| [LSM])[[:space:]]+[[:xdigit:]]+,[0-9]+$' "$scratch/raw" > "$scratch/trace"
    trace_output=$("$simulator" -s 1 -E 1 -b 6 --l2 "$l2" -t "$scratch/trace")
    cg_output=$(awk '
        /^events:/ { for (i = 2; i <= NF; ++i) col[$i] = i }
        /^summary:/ {
            if (!col["Dr"] || !col["Dw"] || !col["D1mr"] || !col["D1mw"] || !col["DLmr"] || !col["DLmw"]) exit 1
            print $(col["Dr"]) + $(col["Dw"]), $(col["D1mr"]) + $(col["D1mw"]), $(col["DLmr"]) + $(col["DLmw"])
            found = 1
        }
        END { if (!found) exit 1 }
    ' "$scratch/cg.out")
    local cg_refs cg_l1 cg_l2 sim_refs sim_l1 sim_l2
    read -r cg_refs cg_l1 cg_l2 <<< "$cg_output"
    sim_refs=$(awk -F: '/^demand_accesses:/ {print $2}' <<< "$trace_output")
    sim_l1=$(sed -n 's/^L1 .* misses:\([0-9]*\) .*/\1/p' <<< "$trace_output")
    sim_l2=$(sed -n 's/^L2 .* misses:\([0-9]*\) .*/\1/p' <<< "$trace_output")

    counts="$sim_refs,$cg_refs,$sim_l1,$cg_l1,$sim_l2,$cg_l2"
    printf '%s,%s\n' "$name" "$counts"
    if [[ "$counts" != "$expected" ]]; then
        printf '%s: expected %s, got %s\n' "$name" "$expected" "$counts" >&2
        return 1
    fi
}

compare aligned ALIGNED 1,4,6 512,4,64 '6,6,5,5,3,3'
compare cross_line CROSS_LINE 1,4,6 512,4,64 '1,1,2,1,2,1'
compare modify MODIFY 1,4,6 512,4,64 '2,1,1,1,1,1'
compare shared_ll SHARED_LL 3,1,6 512,1,64 '3,3,3,3,2,3'
