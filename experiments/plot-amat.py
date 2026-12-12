"""Render the report figures from the archived AMAT tables (Matplotlib)."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from amat import BASE
from experiment import EXP, WORKLOADS, read_csv

rows = read_csv(EXP / "rankings.csv")
nominal = [r for r in rows if (r["memory_ns"], r["extra_ns_per_64B"]) == ("80", "0")]
winner = nominal[0]["config_id"]
cfg = {r["config_id"]: r for r in read_csv(EXP / "configs.csv")}
blue, orange, green, purple = "#13628a", "#bb4a19", "#087565", "#704295"
plt.rcParams.update({"font.size": 10, "axes.spines.top": False, "axes.spines.right": False,
                     "savefig.dpi": 160, "axes.axisbelow": True})
fig, (ax, bars) = plt.subplots(1, 2, figsize=(11, 4.3), layout="constrained")
for size, color in [("64", "#8495a5"), ("128", blue)]:
    batch = [r for r in nominal if cfg[r["config_id"]]["line_B"] == size]
    ax.scatter([float(r["area_mm2"]) for r in batch], [float(r["geomean_relative_amat"]) for r in batch],
               s=15, alpha=.65, color=color, label=f"{size} B lines")
for key, marker, color, label in [(BASE, "s", "#222222", "i7 baseline"), (winner, "*", orange, "Selected")]:
    r = next(r for r in nominal if r["config_id"] == key)
    ax.scatter(float(r["area_mm2"]), float(r["geomean_relative_amat"]), s=100, marker=marker, color=color, label=label)
ax.set(xlabel="CACTI footprint (mm²)", ylabel="Relative AMAT (geometric mean)", title="Eligible designs at 80 ns")
ax.legend(frameon=False, fontsize=9)
detail = read_csv(EXP / "amat.csv")
for offset, key, color, label in [(-.19, BASE, "#8495a5", "i7 baseline"), (.19, winner, blue, "Selected")]:
    group = {r["workload"]: float(r["amat_ns"]) for r in detail if r["config_id"] == key
             and (r["memory_ns"], r["extra_ns_per_64B"]) == ("80", "0")}
    bars.bar([n + offset for n in range(len(WORKLOADS))], [group[w] for w in WORKLOADS], width=.37, color=color, label=label)
bars.set(xticks=range(len(WORKLOADS)), xticklabels=WORKLOADS, ylabel="AMAT (ns per demand)", title="Baseline and selected design")
bars.legend(frameon=False)
for panel in (ax, bars):
    panel.grid(axis="y", alpha=.2)
fig.savefig(EXP / "design-space.png")
plt.close(fig)

fig, (ax, stress) = plt.subplots(1, 2, figsize=(11.5, 4.5), layout="constrained")
contenders = [winner, nominal[1]["config_id"], "8k1w-128k4w-128b", "16k2w-128k2w-128b"]
for key, color in zip(contenders, (blue, green, purple, orange)):
    batch = [r for r in rows if r["config_id"] == key and r["extra_ns_per_64B"] == "0"]
    ax.plot([int(r["memory_ns"]) for r in batch], [int(r["rank"]) for r in batch], marker="o", linestyle="none", color=color, label=key)
ax.set(xticks=[40, 80, 120, 160], yticks=range(1, 8), ylim=(7.3, .7), xlabel="Main-memory penalty (ns)",
       ylabel="Rank (1 = best)", title="Ranking at four memory latencies")
ax.legend(frameon=False, fontsize=8, loc="lower left")
scenarios = [("0", "0"), ("4", "0"), ("4", "1")]
for key, color in [(winner, blue), (contenders[-1], orange)]:
    group = {(r["extra_ns_per_64B"], r["l1_refill_extra_ns_per_64B"]): float(r["geomean_relative_amat"])
             for r in rows if r["memory_ns"] == "80" and r["config_id"] == key}
    stress.plot(range(3), [group[s] for s in scenarios], marker="o", color=color, label=key)
stress.set(xticks=range(3), xticklabels=["0 / 0", "4 / 0", "4 / 1"], ylabel="Relative AMAT (geometric mean)",
           xlabel="Extra ns per 64 B on DRAM / L2→L1 fills", title="128 B fill-cost sensitivity at 80 ns")
stress.legend(frameon=False, fontsize=8)
for panel in (ax, stress):
    panel.grid(axis="y", alpha=.2)
fig.savefig(EXP / "latency-sensitivity.png")
plt.close(fig)
