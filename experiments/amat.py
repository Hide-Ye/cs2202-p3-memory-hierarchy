"""Score each workload, then rank on the equally weighted geometric mean."""
from collections import defaultdict
from math import prod

from experiment import EXP, WORKLOADS, read_csv, save_csv

BASE = "32k8w-256k8w-64b"
# Nominal 80 ns comes from the rounded Core i7 DDR3-1333 measurement in DESIGN.md.
SCENARIOS = [(latency, 0, 0) for latency in (40, 80, 120, 160)] + [(80, 4, 0), (80, 4, 1)]


def main():
    configs = {r["config_id"]: r for r in read_csv(EXP / "configs.csv") if r["status"] == "eligible"}
    counts = {(r["workload"], r["config_id"]): r for r in read_csv(EXP / "scan-counts.csv")}
    assert len(counts) == len(configs) * len(WORKLOADS)
    # Cross-check the overlapping cases against the previous milestone's separate replay.
    by_layout = {(r["l1"], r["l2"], r["victim_entries"]): key for key, r in configs.items()}
    assert len(by_layout) == len(configs)
    for old in read_csv(EXP / "results.csv"):
        if old["within_budget"] == "0":
            continue
        key = by_layout[old["l1"], old["l2"], old["victim_entries"]]
        row = counts[old["workload"], key]
        assert all(row[k] == old[k] for k in row if k != "config_id")

    detail, ranking = [], []
    for latency, fill, refill in SCENARIOS:
        ratios = defaultdict(dict)
        scenario = dict(memory_ns=latency, extra_ns_per_64B=fill, l1_refill_extra_ns_per_64B=refill)
        for work in WORKLOADS:
            values = {}
            for key, cfg in configs.items():
                r = counts[work, key]
                cache_ns = sum(int(r[k]) * float(cfg[t]) for k, t in (
                    ("l1_accesses", "l1_ns"), ("vc_queries", "vc_ns"), ("l2_accesses", "l2_ns")))
                extra_beats = int(cfg["line_B"]) // 64 - 1
                penalty = latency + fill * extra_beats
                cache_ns += int(r["l2_accesses"]) * refill * extra_beats
                demand = int(r["demand_accesses"])
                assert demand == int(counts[work, BASE]["demand_accesses"])
                values[key] = (cache_ns + int(r["memory_requests"]) * penalty) / demand
            for key, ns in values.items():
                ratio = ns / values[BASE]
                ratios[key][work] = ratio
                detail.append(dict(**scenario, workload=work, config_id=key, amat_ns=ns, relative_amat=ratio))
        scores = {key: prod(group.values()) ** (1 / len(WORKLOADS)) for key, group in ratios.items()}
        assert scores[BASE] == 1
        order = sorted(scores, key=lambda k: (scores[k], float(configs[k]["area_mm2"]), k))
        for rank, key in enumerate(order, start=1):
            ranking.append(dict(**scenario, rank=rank, config_id=key, area_mm2=configs[key]["area_mm2"],
                                geomean_relative_amat=scores[key], **ratios[key]))
    save_csv(EXP / "amat.csv", detail)
    save_csv(EXP / "rankings.csv", ranking)


if __name__ == "__main__":
    main()
