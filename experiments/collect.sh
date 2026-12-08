#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
cd "$(dirname "$0")/.."
archive=${POLYBENCH_ARCHIVE:-../polybench-c-4.2.1-beta.tar.gz}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
output=${CAPTURE_DIR:-experiments}
mkdir -p "$output/recorded" "$output/traces"
tar -xf "$archive" -C "$work"
pb="$work/polybench-c-4.2.1-beta"
printf 'workload,dataset,records,trace_sha256\n' > "$work/manifest.csv"
for name in gemm jacobi-2d nussinov mvt; do
    dataset=SMALL
    if [[ $name == mvt ]]; then dataset=MEDIUM; fi
    source=$(find "$pb" -name "$name.c" -print -quit)
    gcc -O2 -fno-inline -fno-pie -no-pie "-D${dataset}_DATASET" -DPOLYBENCH_DUMP_ARRAYS \
        -I "$pb/utilities" "$source" "$pb/utilities/polybench.c" -lm -o "$work/bench"
    range=$(nm -S --defined-only "$work/bench" | awk '$4 ~ /^kernel_/ {print $1, $2}')
    read -r start length <<< "$range"
    [[ -n $start && -n $length && $(wc -l <<< "$range") -eq 1 ]]
    setarch x86_64 -R "${VALGRIND:-valgrind}" --quiet --tool=lackey --trace-mem=yes \
        --log-file="$work/raw" "$work/bench" >/dev/null 2>"$work/stderr" || { tail -c 2000 "$work/stderr" >&2; exit 1; }
    # Attribute each data reference to its preceding instruction. Exclude setup and output.
    gawk -v first="0x$start" -v size="0x$length" '
        BEGIN { lo=strtonum(first); hi=lo+strtonum(size) }
        /^I / { split($2, fields, ","); pc=strtonum("0x" fields[1]); active=(lo<=pc && pc<hi) }
        active && /^ [LSM] / { print }
    ' "$work/raw" > "$work/$name.trace"
    test -s "$work/$name.trace"
    gzip -n -c "$work/$name.trace" > "$work/$name.trace.gz"
    mv "$work/$name.trace.gz" "$output/recorded/$name.trace.gz"
    mv "$work/$name.trace" "$output/traces/$name.trace"
    file="$output/traces/$name.trace"
    printf '%s,%s,%s,%s\n' "$name" "$dataset" "$(wc -l < "$file")" "$(sha256sum "$file" | cut -d' ' -f1)" >> "$work/manifest.csv"
done
cp "$work/manifest.csv" "$output/recorded/manifest.csv"
cat "$output/recorded/manifest.csv"
