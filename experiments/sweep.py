"""Screen cache pairs with CACTI before replaying the four frozen kernels."""
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

from experiment import (EXP, LAYOUTS, VICTIM_ENTRIES, area_mm2, read_csv,
                        reference_design, save_csv, trace_manifest)
from replay import replay, unpack


def configurations():
    arrays = read_csv(EXP / "scan-arrays.csv")
    legacy, budget = reference_design()
    configs = []
    levels = {}
    for l1, l2 in product(arrays, repeat=2):
        if int(l1["capacity_B"]) > 32*1024 or int(l2["capacity_B"]) < 64*1024 or l1["line_B"] != l2["line_B"]:
            continue
        def label(a):
            return f"{int(a['capacity_B'])//1024}k{a['cacti_associativity']}w"
        name = f"{label(l1)}-{label(l2)}-{l1['line_B']}b"
        pair = (l1["array"], l2["array"])
        entries_list = VICTIM_ENTRIES if pair in LAYOUTS.values() else (0,)
        for entries in entries_list:
            key = f"{name}-v{entries}" if entries else name
            vc = legacy[f"VC{entries}"] if entries else {}
            area = None
            status = "no_cacti_organization"
            if l1["area_mm2"] and l2["area_mm2"]:
                area = area_mm2(l1, l2, vc)
                status = "eligible" if area <= budget else "over_budget"
            configs.append(dict(config_id=key, l1=l1["array"], l2=l2["array"], line_B=l1["line_B"],
                                victim_entries=entries, area_mm2=area if area is not None else "",
                                l1_ns=l1["access_ns"], l2_ns=l2["access_ns"], vc_ns=vc.get("access_ns", 0),
                                status=status))
            if status == "eligible":
                levels[key] = (l1, l2, entries)
    return configs, levels


def main():
    configs, levels = configurations()
    manifest = trace_manifest()
    assert len(configs) == 384 + 4 and len({c["config_id"] for c in configs}) == len(configs)
    rows = []
    with TemporaryDirectory() as scratch, ThreadPoolExecutor(max_workers=4) as pool:
        trace = Path(scratch) / "kernel.trace"
        for entry in manifest:
            unpack(entry, trace)
            for key, counts in zip(levels, pool.map(lambda args: replay(trace, *args), levels.values())):
                rows.append(dict(workload=entry["workload"], dataset=entry["dataset"],
                                 trace_id=entry["trace_sha256"], config_id=key, **counts))
            print(f"{entry['workload']}: {len(levels)} eligible configurations", flush=True)
    save_csv(EXP / "configs.csv", configs)
    save_csv(EXP / "scan-counts.csv", rows)


if __name__ == "__main__":
    main()
