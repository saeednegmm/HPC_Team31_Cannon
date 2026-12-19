"""Correctness tests: every parallel result must equal the sequential one.
Usage: python scripts/run_tests.py"""
import os, sys, tempfile
from common import MPI, OMP, SEQ, csv_row, mpi, run

failed = total = 0


def check(name, ok, detail=""):
    global failed, total
    total += 1
    if not ok:
        failed += 1
        print("FAIL", name, detail)


SIZES = [1, 2, 3, 5, 7, 16, 37, 64, 100, 129, 250]
for n in SIZES:
    for t in (1, 2, 3, 4, 6, 8, 9, 16):
        r = csv_row(run([OMP, "-n", n, "-t", t, "--verify", "--csv"]))
        check("openmp n=%d t=%d" % (n, t), r["check"] == "OK", r)
    for q in (2, 3, 5, 8):
        r = csv_row(run([OMP, "-n", n, "-t", 4, "-q", q, "--verify", "--csv"]))
        check("openmp n=%d q=%d" % (n, q), r["check"] == "OK", r)
    for p in (1, 2, 3, 4, 5, 9, 16):
        r = csv_row(mpi(p, "-n", n, "--verify", "--csv"))
        q = min(int(p ** 0.5), n)
        check("mpi n=%d p=%d" % (n, p), r["check"] == "OK" and r["workers"] == q * q, r)

# The three programs must write identical files for the same input files
with tempfile.TemporaryDirectory() as d:
    out = [os.path.join(d, x) for x in ("s.txt", "o.txt", "m.txt")]
    files = ["-A", "data/A4.txt", "-B", "data/B4.txt", "-o"]
    codes = [run([SEQ, *files, out[0]]).returncode,
             run([OMP, "-t", 4, *files, out[1]]).returncode,
             mpi(4, *files, out[2]).returncode]
    texts = [open(f).read() for f in out] if codes == [0, 0, 0] else []
    check("file input and output", len(texts) == 3 and len(set(texts)) == 1, codes)

# Independent reference: plain Python, not our own C++ kernel
def load(p):
    v = [float(x) for x in open(p).read().split()]
    n = int(v[0])
    return n, [v[1 + i * n:1 + (i + 1) * n] for i in range(n)]


with tempfile.TemporaryDirectory() as d:
    f = os.path.join(d, "c.txt")
    mpi(4, "-A", "data/A4.txt", "-B", "data/B4.txt", "-o", f)
    (n, A), (_, B), (_, C) = load("data/A4.txt"), load("data/B4.txt"), load(f)
    ref = [[sum(A[i][k] * B[k][j] for k in range(n)) for j in range(n)] for i in range(n)]
    check("independent reference", C == ref, C)

# Wrong usage must give an error code, not a crash or a hang
for args in ([], ["-n", "-5"], ["-x", "1"], ["-A", "data/A4.txt"],
             ["-A", "missing.txt", "-B", "data/B4.txt"]):
    for name, r in (("seq", run([SEQ, *args])), ("omp", run([OMP, *args])), ("mpi", mpi(4, *args))):
        check("%s rejects %s" % (name, args), r.returncode != 0 and "Error" in r.stderr, r.stderr)

print("%d checks, %d failed" % (total, failed))
sys.exit(1 if failed else 0)
