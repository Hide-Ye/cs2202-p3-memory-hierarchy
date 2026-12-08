#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
tar -xf "${CACTI_ARCHIVE:-../cacti-master.tar.gz}" -C "$work"
cd "$work/cacti-master"
make -j4 > "$work/build.log" 2>&1 || { tail -30 "$work/build.log"; exit 1; }
python3 - "$root" <<'PY'
import csv
import itertools
import re
import subprocess
import sys
from pathlib import Path

output_dir = Path(sys.argv[1]) / "experiments/cacti-output"
output_dir.mkdir(exist_ok=True)
template = Path("cache.cfg").read_text()
legacy = [("L1base",32768,8), ("L2base",262144,8),
                         ("L1small",16384,4), ("L2small",131072,8),
                         ("VC8",512,0), ("VC16",1024,0)]
legacy_names = {(size, ways, 64): name for name, size, ways in legacy}
grid = itertools.product((8, 16, 32, 64, 128, 256, 512), (1, 2, 4, 8), (64, 128))
keys = dict.fromkeys([*legacy_names, *((kb*1024, ways, line) for kb, ways, line in grid)])
rows = []
for size, ways, line in keys:
    name = legacy_names.get((size, ways, line), f"{size//1024}k-{ways}w-{line}b")
    cfg = template
    for key, value in [("size (bytes)",size), ("associativity",ways), ("technology (u)",0.032), ("block size (bytes)",line)]:
        cfg, changes = re.subn("^-" + re.escape(key) + r" [^\n]+", f"-{key} {value}", cfg, flags=re.M)
        assert changes == 1, key
    if not ways:
        cfg += "\n-search port 1\n"
    Path("stage.cfg").write_text(cfg)
    run = subprocess.run(["./cacti", "-infile", "stage.cfg"], capture_output=True, text=True)
    out = run.stdout
    if "ERROR: no valid data array organizations found" in out and (size, ways, line) not in legacy_names:
        rows.append([name, size, ways, line, 32, "", "", "", ""])
        continue
    if run.returncode or "Cache height x width (mm):" not in out:
        print(name, run.returncode, run.stderr, out[-1000:], flush=True)
        raise ValueError(f"CACTI could not measure {name}")
    if (size, ways, line) in legacy_names:
        (output_dir / f"{name}.txt").write_text("\n".join(line.expandtabs().rstrip() for line in out.rstrip().splitlines()) + "\n")
    height, width = map(float, re.search(r"Cache height x width \(mm\):\s*([\d.]+) x ([\d.]+)",out).groups())
    latency = float(re.search(r"Access time \(ns\):\s*([\d.]+)",out)[1])
    rows.append([name,size,ways,line,32,height,width,height*width,latency])
grid_rows = [row for row in rows if row[2] > 0]
for filename, data in [("cacti.csv", rows[:len(legacy)]), ("scan-arrays.csv", grid_rows)]:
    with (Path(sys.argv[1])/"experiments"/filename).open("w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow("array,capacity_B,cacti_associativity,line_B,node_nm,height_mm,width_mm,area_mm2,access_ns".split(","))
        writer.writerows(data)
PY
cat "$root/experiments/cacti.csv"
