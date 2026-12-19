"""Builds Report_Team31.docx from results/timings.csv and live program output."""
import csv, os
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from docx import Document
from docx.shared import Inches, Pt
from PIL import Image, ImageDraw, ImageFont
from common import OMP, ROOT, SEQ, mpi, run

os.chdir(ROOT)
rows = list(csv.DictReader(open("results/timings.csv")))
get = {(r["program"], int(r["n"]), int(r["workers"])): r for r in rows}
SIZES = (240, 480, 960, 1920)

def shot(name, title, r):
    assert r.returncode == 0, r.stderr
    lines = ["> " + title] + r.stdout.replace("\r", "").rstrip().split("\n")
    font = ImageFont.truetype("consola.ttf", 22)
    im = Image.new("RGB", (int(max(map(len, lines)) * 12.2) + 40, len(lines) * 28 + 30), "#111111")
    d = ImageDraw.Draw(im)
    for i, l in enumerate(lines): d.text((20, 15 + i * 28), l, font=font, fill="#f0f0f0")
    im.save("results/" + name)

F = ["-A", "data/A4.txt", "-B", "data/B4.txt"]; S = " ".join(F)
shot("out_seq.png", "sequential " + S, run([SEQ, *F]))
shot("out_omp.png", "openmp_cannon %s -t 4 --verify" % S, run([OMP, *F, "-t", 4, "--verify"]))
shot("out_mpi.png", "mpiexec -n 4 mpi_cannon %s --verify" % S, mpi(4, *F, "--verify"))
shot("out_big.png", "mpiexec -n 9 mpi_cannon -n 1000 --verify", mpi(9, "-n", 1000, "--verify"))

fig, ax = plt.subplots(1, 2, figsize=(9, 3.6), sharey=True)
for a, p, t, ws in ((ax[0], "openmp", "OpenMP", (1, 2, 4, 8, 9, 16)), (ax[1], "mpi", "MPI", (1, 4, 9, 16))):
    for n in SIZES: a.plot(ws, [float(get[p, n, w]["speedup"]) for w in ws], "o-", label="n = %d" % n)
    a.axhline(1, color="gray", lw=1, ls="--"); a.set_title(t); a.grid(alpha=.3); a.set_xticks(ws)
    a.set_xlabel("threads" if p == "openmp" else "processes")
ax[0].set_ylabel("speedup over sequential"); ax[0].legend()
fig.tight_layout(); fig.savefig("results/speedup.png", dpi=160)

d = Document(); d.styles["Normal"].font.name = "Calibri"; d.styles["Normal"].font.size = Pt(11)
H, P = d.add_heading, d.add_paragraph
def bullets(*xs):
    for x in xs: P(x, style="List Bullet")
def table(head, body):
    t = d.add_table(rows=1, cols=len(head), style="Light Grid Accent 1")
    for c, x in zip(t.rows[0].cells, head): c.text = x
    for b in body:
        for c, x in zip(t.add_row().cells, b): c.text = str(x)
    P()
H("Parallel Cannon's Algorithm", 0)
P("High Performance Computing, Fall 2026. Project #6, Team 31")
table(("ID", "Name"), (("2301032", "Jana Mohamed Omar El khattab Ameen Mohamed"), ("23P0255", "Saeed Mohamed Elsaid Negm"),
      ("23P0082", "Zeyad Ahmed Hamdy Gowaily"), ("23P0096", "Omar Tamer Mohamed Hassan Moussa"), ("23P0067", "Yehia Mohamed Magdy Saad")))
P("AI disclosure: the source code and this report were generated with Claude Code (Anthropic).")
H("1. Implementation")
P("The programs compute C = A x B for n x n matrices. Cannon's algorithm cuts each matrix into q x q blocks, where q = √p. It works in four stages:")
bullets("Partition: position (i,j) receives blocks A(i,j) and B(i,j).",
        "Alignment: row i of A moves i steps left and column j of B moves j steps up, with wraparound.",
        "Compute: multiply the local blocks and add to C(i,j), then shift A one step left and B one step up. This is done q times.",
        "Collect: the C blocks are put together into the result.")
P("When n is not divisible by q, the last blocks are padded with zeros. All three programs use the same multiplication loop (i-k-j order), so the comparison is fair.")
H("Sequential", 2); P("The standard O(n³) multiplication on one core. It is the baseline for the speedup.")
H("OpenMP", 2)
P("Threads share the block multiplications through a parallel for loop. Memory is shared, so a shift only exchanges block pointers and copies no data. The implicit barrier after each loop stops a shift from starting before all multiplications finish. The thread count is set with -t; the grid is chosen so the blocks divide evenly between the threads.")
H("MPI", 2)
P("Processes form a periodic mesh made with MPI_Cart_create. Rank 0 distributes the blocks with MPI_Scatterv, shifts use MPI_Sendrecv_replace, and MPI_Gatherv collects C. If the number of processes is not a perfect square, the largest square that fits is used and the others stay idle.")
H("2. Input and output")
P("Input is a pair of text files or a random matrix of any size. The images below show the captured output of real runs.")
for f, w in (("out_seq", 3.6), ("out_omp", 4.4), ("out_mpi", 4.6), ("out_big", 4.2)): d.add_picture("results/%s.png" % f, Inches(w))
H("3. Testing")
P("scripts/run_tests.py ran 226 checks and all passed. They cover 11 sizes from 1 to 250, 1 to 16 threads and 1 to 16 processes (including non-square counts), several block grids, file input and output, and wrong arguments. Parallel results are compared with the sequential algorithm, and one case with a separate Python calculation.")
H("4. Time comparison")
P("Machine: Intel Core i7-13650HX laptop (14 cores, 20 logical processors), 16 GB RAM, Windows 11, GCC 16.2 with -O3 -march=native, MS-MPI 10.1.1. Each value is the median of 7 runs. Parallel times include partitioning and collecting. Other applications were open during the runs. All MPI processes ran on this one machine.")
def sec(p, n, w): return "%.2f" % (1000 * float(get[p, n, w]["median_s"]))
P("Median time in milliseconds:")
cols = [("openmp", w) for w in (1, 4, 9, 16)] + [("mpi", w) for w in (1, 4, 9, 16)]
table(["n", "Seq"] + [("OMP " if p == "openmp" else "MPI ") + str(w) for p, w in cols],
      [[n, sec("sequential", n, 1)] + [sec(p, n, w) for p, w in cols] for n in SIZES])
d.add_picture("results/speedup.png", Inches(6.2))
P("The plot also includes OpenMP with 2 and 8 threads. All values are in results/timings.csv.")
H("5. Conclusion")
s = lambda p, n, w: get[p, n, w]["speedup"]
bullets("Small matrices (n = 240): sequential is fastest. Copying blocks and synchronising cost more than the parallel work saves.",
        "Large matrices (n = 1920): with 16 workers OpenMP is %s times and MPI %s times faster than sequential. The best result is OpenMP with 8 threads, %s times faster." % (s("openmp", 1920, 16), s("mpi", 1920, 16), s("openmp", 1920, 8)),
        "Some speedups are larger than the number of threads, for example %s with 2 threads at n = 1920. The likely reason is the cache: Cannon's smaller blocks fit in it better than the full matrices. We did not measure cache misses." % s("openmp", 1920, 2),
        "More workers do not always help. The processor has both fast and slow cores, and the steps wait for the slowest worker, which probably explains part of this.",
        "On one machine OpenMP and MPI are close for large matrices. OpenMP is simpler and avoids message copies; MPI can also run across several machines, which we did not test.")
d.save("Report_Team31.docx")
