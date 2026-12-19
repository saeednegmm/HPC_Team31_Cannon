"""Times the three programs; the median of several runs goes to results/timings.csv.
Usage: python scripts/benchmark.py [runs]"""
import csv, os, statistics, sys
from common import OMP, ROOT, SEQ, csv_row, mpi, run

RUNS = int(sys.argv[1]) if len(sys.argv) > 1 else 5
SIZES = (240, 480, 960, 1920)         # divisible by every grid side used here
WORKERS = (1, 4, 9, 16)               # perfect squares, so both programs use all of them

configs = [(SEQ, n, 1) for n in SIZES]
configs += [(prog, n, w) for n in SIZES for w in WORKERS for prog in (OMP, "mpi")]
configs += [(OMP, n, w) for n in SIZES for w in (2, 8)]   # OpenMP also takes non-squares
results = {c: [] for c in configs}
# Whole rounds, so a slow moment of the machine does not hit one setup only
for i in range(RUNS):
    for prog, n, w in configs:
        if prog == "mpi":
            r = mpi(w, "-n", n, "--csv")
        elif prog == OMP:
            r = run([OMP, "-n", n, "-t", w, "--csv"])
        else:
            r = run([SEQ, "-n", n, "--csv"])
        results[(prog, n, w)].append(csv_row(r))
    print("round", i + 1, "of", RUNS, "done", flush=True)

rows = []
for rs in results.values():
    t = [r["total"] for r in rs]
    rows.append(dict(program=rs[0]["name"], n=rs[0]["n"], workers=rs[0]["workers"], grid=rs[0]["grid"],
                     runs=len(rs), median_s=statistics.median(t), min_s=min(t), max_s=max(t),
                     compute_median_s=statistics.median(r["compute"] for r in rs)))
base = {r["n"]: r["median_s"] for r in rows if r["program"] == "sequential"}
for r in rows:
    r["speedup"] = round(base[r["n"]] / r["median_s"], 2)
    for k in ("median_s", "min_s", "max_s", "compute_median_s"):
        r[k] = round(r[k], 6)
rows.sort(key=lambda r: (r["n"], r["program"] != "sequential", r["program"], r["workers"]))
with open(os.path.join(ROOT, "results", "timings.csv"), "w", newline="") as f:
    w = csv.DictWriter(f, rows[0].keys())
    w.writeheader()
    w.writerows(rows)
for r in rows:
    print("%-10s n=%-5d workers=%-3d %.4f s  x%.2f" % (r["program"], r["n"], r["workers"], r["median_s"], r["speedup"]))
