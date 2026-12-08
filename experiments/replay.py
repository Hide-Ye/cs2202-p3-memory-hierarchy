"""Verify the archived traces and replay the serial L1 / victim / L2 hierarchy."""
import csv
import gzip
import hashlib
import subprocess
import tempfile
from pathlib import Path

EXP = Path("experiments")
RECORDED = EXP / "recorded"


def read_csv(path):
    with path.open(newline="") as file:
        return list(csv.DictReader(file))


def save_csv(path, rows):
    with tempfile.NamedTemporaryFile(mode="w", dir=path.parent, delete=False, newline="") as file:
        writer = csv.DictWriter(file, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    Path(file.name).replace(path)


def unpack(entry, trace):
    digest = hashlib.sha256()
    records = 0
    with gzip.open(RECORDED / (entry["workload"] + ".trace.gz"), "rb") as src, trace.open("wb") as dest:
        while chunk := src.read(1024 * 1024):
            digest.update(chunk)
            records += chunk.count(b"\n")
            dest.write(chunk)
    if digest.hexdigest() != entry["trace_sha256"] or records != int(entry["records"]):
        raise ValueError(f"Trace verification failed for {entry['workload']}")


def replay(trace, l1, l2, entries):
    def geometry(array):
        ways = int(array["cacti_associativity"])
        block = int(array["line_B"])
        sets = int(array["capacity_B"]) // (ways * block)
        return [str(sets.bit_length() - 1), str(ways), str(block.bit_length() - 1)]

    s, ways, b = geometry(l1)
    args = ["build/csim", "-s", s, "-E", ways, "-b", b, "--l2", ",".join(geometry(l2)),
            "--victim", str(entries), "-t", str(trace)]
    lines = subprocess.check_output(args, text=True).splitlines()
    row = {"demand_accesses": int(lines[0].split(":")[1])}
    for line in lines[1:]:
        level, *pairs = line.lower().split()
        for pair in pairs:
            name, value = pair.split(":")
            row[f"{level}_{name}"] = int(value)
    if not entries:
        row.update(dict.fromkeys(("vc_queries", "vc_hits", "vc_compulsory", "vc_capacity", "vc_conflict"), 0))
    for level in ("l1", "l2"):
        assert row[level + "_misses"] == sum(row[level + "_" + kind] for kind in ("compulsory", "capacity", "conflict"))
        assert row[level + "_accesses"] == row[level + "_hits"] + row[level + "_misses"]
    assert row["vc_queries"] == (row["l1_misses"] if entries else 0)
    assert row["vc_hits"] == row["vc_capacity"] + row["vc_conflict"] and row["vc_compulsory"] == 0
    assert row["l2_accesses"] == row["l1_misses"] - row["vc_hits"]
    row["memory_requests"] = row["l2_misses"]
    return row


def main():
    arrays = {r["array"]: r for r in read_csv(EXP / "cacti.csv")}
    budget = sum(float(arrays[k]["area_mm2"]) for k in ("L1base", "L2base"))
    results = []
    manifest = read_csv(RECORDED / "manifest.csv")
    assert sorted(r["workload"] for r in manifest) == ["gemm", "jacobi-2d", "mvt", "nussinov"]
    with tempfile.TemporaryDirectory() as scratch:
        trace = Path(scratch) / "kernel.trace"
        for entry in manifest:
            unpack(entry, trace)
            for layout in ("base", "small"):
                l1, l2 = arrays["L1" + layout], arrays["L2" + layout]
                for entries in (0, 8, 16):
                    vc_area = float(arrays["VC" + str(entries)]["area_mm2"]) if entries else 0
                    area = float(l1["area_mm2"]) + float(l2["area_mm2"]) + vc_area
                    counts = replay(trace, l1, l2, entries)
                    l1_counts = [v for k, v in counts.items() if k.startswith("l1_") or k == "demand_accesses"]
                    if entries == 0:
                        baseline = l1_counts
                    assert l1_counts == baseline
                    results.append(dict(workload=entry["workload"], dataset=entry["dataset"],
                                        trace_id=entry["trace_sha256"], config_id=f"{layout}-v{entries}",
                                        l1=l1["array"], l2=l2["array"], victim_entries=entries,
                                        area_mm2=f"{area:.9f}", within_budget=int(area <= budget), **counts))
    save_csv(EXP / "results.csv", results)
    print(f"Verified {len(manifest)} traces and wrote {len(results)} configurations to experiments/results.csv")


if __name__ == "__main__":
    main()
