"""Shared experiment inputs, area constraint and CSV I/O for all three stages."""
import csv
import tempfile
from pathlib import Path

WORKLOADS = ("gemm", "jacobi-2d", "nussinov", "mvt")
LAYOUTS = {"base": ("L1base", "L2base"), "small": ("L1small", "L2small")}
VICTIM_ENTRIES = (0, 8, 16)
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


def trace_manifest():
    manifest = read_csv(RECORDED / "manifest.csv")
    assert sorted(row["workload"] for row in manifest) == sorted(WORKLOADS)
    return manifest


def area_mm2(l1, l2, victim=None):
    area = float(l1["area_mm2"]) + float(l2["area_mm2"])
    return area + float(victim["area_mm2"]) if victim else area


def reference_design():
    arrays = {row["array"]: row for row in read_csv(EXP / "cacti.csv")}
    l1, l2 = LAYOUTS["base"]
    return arrays, area_mm2(arrays[l1], arrays[l2])
