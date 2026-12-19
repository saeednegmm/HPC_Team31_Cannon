"""Shared helpers: where the programs are and how to run them."""
import os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXT = ".exe" if os.name == "nt" else ""
SEQ, OMP, MPI = (os.path.join(ROOT, "bin", p + EXT)
                 for p in ("sequential", "openmp_cannon", "mpi_cannon"))
# Set MPIEXEC when mpiexec is not on the PATH
MPIEXEC = os.environ.get("MPIEXEC") or shutil.which("mpiexec")
if not MPIEXEC:
    sys.exit("mpiexec not found: install MPI or set the MPIEXEC variable")


def run(cmd):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True, cwd=ROOT)


def mpi(p, *args):
    return run([MPIEXEC, "-n", p, MPI, *args])


def csv_row(result):
    """name,n,workers,grid,total_s,compute_s,check"""
    if result.returncode != 0:
        sys.exit("run failed (%d): %s %s" % (result.returncode, result.stdout, result.stderr))
    f = result.stdout.strip().split(",")
    return dict(name=f[0], n=int(f[1]), workers=int(f[2]), grid=int(f[3]),
                total=float(f[4]), compute=float(f[5]), check=f[6])
