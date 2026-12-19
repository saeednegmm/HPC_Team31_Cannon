// openmp_cannon.cpp - Cannon's algorithm on shared memory with OpenMP
// AI disclosure: this code was generated with Claude Code (Anthropic).
//
// The matrices are cut into q x q blocks and every block position (i,j) plays
// the role of one process of the mesh. Memory is shared, so "shifting" a block
// means handing over its pointer: no matrix data is copied between steps.
#include "common.h"
#include <chrono>
#include <omp.h>

// Same clock as the sequential program. omp_get_wtime() only ticks every few
// milliseconds with MinGW on Windows, which is too coarse for small matrices.
static double now() {
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Smallest q where the q*q blocks divide evenly between the threads.
static int chooseGrid(int threads, int n) {
    int q = 1;
    while ((q * q) % threads != 0) q++;
    return std::min(q, n);
}

int main(int argc, char** argv) {
    Options o = parseOptions(argc, argv);
    if (o.help) { std::cout << usageText(); return 0; }
    Matrix A, B;
    int n = 0;
    if (o.error.empty()) o.error = loadInput(o, A, B, n);
    if (!o.error.empty()) { std::cerr << "Error: " << o.error << "\n" << usageText(); return 1; }

    omp_set_dynamic(0);
    const int wanted = o.threads > 0 ? o.threads : omp_get_max_threads();
    const int q  = o.grid > 0 ? std::min(o.grid, n) : chooseGrid(wanted, n);
    const int m  = (n + q - 1) / q;      // block side; the last blocks are zero padded
    const int qq = q * q;
    const size_t mm = (size_t)m * m;

    Matrix C((size_t)n * n, 0.0);
    int used = 1;
    double tStart = now(), tCompute0 = 0, tCompute1 = 0;

    std::vector<std::vector<double> > blkA(qq), blkB(qq), blkC(qq);
    std::vector<const double*> curA(qq), curB(qq), nextA(qq), nextB(qq);

    #pragma omp parallel num_threads(wanted)
    {
        #pragma omp single
        used = omp_get_num_threads();

        // 1) Partition: copy the matrices into contiguous blocks
        #pragma omp for schedule(static)
        for (int b = 0; b < qq; b++) {
            const int bi = b / q, bj = b % q;
            blkA[b].assign(mm, 0.0);
            blkB[b].assign(mm, 0.0);
            blkC[b].assign(mm, 0.0);
            const int cols = std::min(m, n - bj * m);
            for (int r = 0; r < m && bi * m + r < n && cols > 0; r++) {
                const double* a = A.data() + (size_t)(bi * m + r) * n + bj * m;
                const double* s = B.data() + (size_t)(bi * m + r) * n + bj * m;
                std::copy(a, a + cols, blkA[b].data() + (size_t)r * m);
                std::copy(s, s + cols, blkB[b].data() + (size_t)r * m);
            }
        }

        // 2) Alignment: row i of A moves i steps left, column j of B moves j steps up
        #pragma omp for schedule(static)
        for (int b = 0; b < qq; b++) {
            const int i = b / q, j = b % q;
            curA[b] = blkA[i * q + (j + i) % q].data();
            curB[b] = blkB[((i + j) % q) * q + j].data();
        }

        #pragma omp single
        tCompute0 = now();

        // 3) q steps of: multiply local blocks, then shift A left and B up by one
        for (int step = 0; step < q; step++) {
            #pragma omp for schedule(static)
            for (int b = 0; b < qq; b++)
                multiplyAdd(curA[b], curB[b], blkC[b].data(), m);
            // the implicit barrier here means nobody shifts before all have multiplied

            #pragma omp for schedule(static)
            for (int b = 0; b < qq; b++) {
                const int i = b / q, j = b % q;
                nextA[b] = curA[i * q + (j + 1) % q];
                nextB[b] = curB[((i + 1) % q) * q + j];
            }
            #pragma omp single
            { curA.swap(nextA); curB.swap(nextB); }
        }

        #pragma omp single
        tCompute1 = now();

        // 4) Collect the blocks of C into the full matrix (padding is dropped)
        #pragma omp for schedule(static)
        for (int b = 0; b < qq; b++) {
            const int bi = b / q, bj = b % q;
            const int cols = std::min(m, n - bj * m);
            for (int r = 0; r < m && bi * m + r < n && cols > 0; r++) {
                const double* s = blkC[b].data() + (size_t)r * m;
                std::copy(s, s + cols, C.data() + (size_t)(bi * m + r) * n + bj * m);
            }
        }
    }
    const double total = now() - tStart;

    if (!o.csv) {
        std::cout << "=== OpenMP Cannon ===\nMatrix size   : " << n << " x " << n
                  << "\nThreads       : " << used << "\nBlock grid    : " << q << " x " << q
                  << " (block " << m << " x " << m << ")\n";
        printMatrix("A", A, n); printMatrix("B", B, n); printMatrix("C = A x B", C, n);
    }
    const char* check = verifyResult(o.verify, A, B, C, n);
    report(o, "openmp", n, used, q, total, tCompute1 - tCompute0, check);
    if (!o.fileOut.empty() && !writeMatrix(o.fileOut, C, n)) { std::cerr << "Error: cannot write " << o.fileOut << "\n"; return 1; }
    return std::string(check) == "WRONG" ? 2 : 0;
}
