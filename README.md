# Parallel Cannon's Algorithm (HPC Project #6, Team 31)

Multiplies two n x n matrices in three ways: sequential, OpenMP and MPI.
The matrix size and the number of threads or processes are chosen at run time.

**AI disclosure:** the code and documentation were generated with Claude Code (Anthropic).

## Build
- Windows, MinGW GCC and MS-MPI: `build_gcc.bat` (this is the build we tested)
- Windows, Visual Studio and MS-MPI: `build.bat` (not tested)
- Linux, g++ and OpenMPI or MPICH: `make` (not tested)

## Run
```
bin\sequential -n 960
bin\openmp_cannon -n 960 -t 8 --verify
mpiexec -n 9 bin\mpi_cannon -n 960 --verify
mpiexec -n 4 bin\mpi_cannon -A data/A4.txt -B data/B4.txt --verify
```
`--help` lists all options. `--verify` compares the result with the sequential algorithm.
When the process count is not a perfect square, MPI uses the largest square that fits.

## Test and benchmark
```
python scripts/run_tests.py
python scripts/benchmark.py
```
Our timings are in `results/timings.csv` and the report is `Report_Team31.docx`.
Set the `MPIEXEC` variable if `mpiexec` is not on the PATH.

During testing, `mpiexec` once stopped with "Failed to post close command error 1717" on the first launch
after a build. It did not happen again in more than 100 launches; if you see it, run the command again.
