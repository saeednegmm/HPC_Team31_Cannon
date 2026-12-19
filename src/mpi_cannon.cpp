// mpi_cannon.cpp - Cannon's algorithm on distributed memory with MPI
// AI disclosure: this code was generated with Claude Code (Anthropic).
//
// Process P(i,j) of a q x q periodic mesh holds one block of A, B and C.
// If the number of processes is not a perfect square, the largest possible
// square mesh is used and the remaining processes stay idle.
#include "common.h"
#include <mpi.h>

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    int worldRank, worldSize;
    MPI_Comm_rank(MPI_COMM_WORLD, &worldRank);
    MPI_Comm_size(MPI_COMM_WORLD, &worldSize);

    // Rank 0 reads the options and the input; n = 0 tells everybody to stop.
    Options o = parseOptions(argc, argv);
    Matrix A, B, C;
    int n = 0;
    if (worldRank == 0 && !o.help) {
        if (o.error.empty()) o.error = loadInput(o, A, B, n);
        if (!o.error.empty()) { std::cerr << "Error: " << o.error << "\n" << usageText(); n = 0; }
    }
    if (worldRank == 0 && o.help) std::cout << usageText();
    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (n == 0) { MPI_Finalize(); return o.help ? 0 : 1; }

    int q = 1;
    while ((q + 1) * (q + 1) <= worldSize && q + 1 <= n) q++;
    const int p = q * q;

    MPI_Comm active;
    MPI_Comm_split(MPI_COMM_WORLD, worldRank < p ? 0 : MPI_UNDEFINED, worldRank, &active);
    int exitCode = 0;

    if (active != MPI_COMM_NULL) {
        // q x q mesh with wraparound in both directions
        int dims[2] = {q, q}, periods[2] = {1, 1}, coords[2], rank;
        MPI_Comm grid;
        MPI_Cart_create(active, 2, dims, periods, 0, &grid);
        MPI_Comm_rank(grid, &rank);
        MPI_Cart_coords(grid, rank, 2, coords);

        const int m = (n + q - 1) / q;   // block side
        const int N = m * q;             // padded size, divisible by q
        const int mm = m * m;
        Matrix a(mm), b(mm), c(mm, 0.0);

        // Rank 0 pads the input with zeros when n is not divisible by q
        Matrix bigA, bigB, bigC;
        if (rank == 0) {
            bigA.assign((size_t)N * N, 0.0);
            bigB.assign((size_t)N * N, 0.0);
            bigC.resize((size_t)N * N);
            for (int i = 0; i < n; i++) {
                std::copy(A.data() + (size_t)i * n, A.data() + (size_t)(i + 1) * n, bigA.data() + (size_t)i * N);
                std::copy(B.data() + (size_t)i * n, B.data() + (size_t)(i + 1) * n, bigB.data() + (size_t)i * N);
            }
        }

        // Datatype for one m x m block inside the N x N matrix. Its extent is
        // set to m doubles so that displacements are counted in units of m.
        MPI_Datatype vec, block;
        MPI_Type_vector(m, m, N, MPI_DOUBLE, &vec);
        MPI_Type_create_resized(vec, 0, (MPI_Aint)m * sizeof(double), &block);
        MPI_Type_commit(&block);
        std::vector<int> counts(p, 1), displs(p);
        for (int r = 0; r < p; r++) displs[r] = (r / q) * N + (r % q);

        MPI_Barrier(grid);
        const double t0 = MPI_Wtime();

        // 1) Partition: P(i,j) receives A(i,j) and B(i,j)
        MPI_Scatterv(bigA.data(), counts.data(), displs.data(), block, a.data(), mm, MPI_DOUBLE, 0, grid);
        MPI_Scatterv(bigB.data(), counts.data(), displs.data(), block, b.data(), mm, MPI_DOUBLE, 0, grid);

        // 2) Alignment: A(i,j) moves i steps left, B(i,j) moves j steps up
        MPI_Status st;
        int src, dst;
        MPI_Cart_shift(grid, 1, -coords[0], &src, &dst);
        MPI_Sendrecv_replace(a.data(), mm, MPI_DOUBLE, dst, 1, src, 1, grid, &st);
        MPI_Cart_shift(grid, 0, -coords[1], &src, &dst);
        MPI_Sendrecv_replace(b.data(), mm, MPI_DOUBLE, dst, 2, src, 2, grid, &st);

        // 3) q steps of: multiply local blocks, then shift A left and B up by one
        int left, right, up, down;
        MPI_Cart_shift(grid, 1, -1, &right, &left);
        MPI_Cart_shift(grid, 0, -1, &down, &up);
        double compute = 0;
        for (int step = 0; step < q; step++) {
            const double tc = MPI_Wtime();
            multiplyAdd(a.data(), b.data(), c.data(), m);
            compute += MPI_Wtime() - tc;
            if (step + 1 < q) {          // a shift after the last step would not be used
                MPI_Sendrecv_replace(a.data(), mm, MPI_DOUBLE, left, 3, right, 3, grid, &st);
                MPI_Sendrecv_replace(b.data(), mm, MPI_DOUBLE, up,   4, down,  4, grid, &st);
            }
        }

        // 4) Collect the blocks of C on rank 0
        MPI_Gatherv(c.data(), mm, MPI_DOUBLE, bigC.data(), counts.data(), displs.data(), block, 0, grid);
        const double total = MPI_Wtime() - t0;

        double maxCompute = 0, maxTotal = 0;   // the slowest process decides
        MPI_Reduce(&compute, &maxCompute, 1, MPI_DOUBLE, MPI_MAX, 0, grid);
        MPI_Reduce(&total, &maxTotal, 1, MPI_DOUBLE, MPI_MAX, 0, grid);

        if (rank == 0) {
            C.resize((size_t)n * n);
            for (int i = 0; i < n; i++)
                std::copy(bigC.data() + (size_t)i * N, bigC.data() + (size_t)i * N + n, C.data() + (size_t)i * n);
            if (!o.csv) {
                std::cout << "=== MPI Cannon ===\nMatrix size   : " << n << " x " << n
                          << "\nProcesses     : " << worldSize << " started, " << p << " used"
                          << "\nProcess mesh  : " << q << " x " << q << " (block " << m << " x " << m << ")\n";
                printMatrix("A", A, n); printMatrix("B", B, n); printMatrix("C = A x B", C, n);
                std::cout.flush();
            }
            const char* check = verifyResult(o.verify, A, B, C, n);
            report(o, "mpi", n, p, q, maxTotal, maxCompute, check);
            if (std::string(check) == "WRONG") exitCode = 2;
            if (!o.fileOut.empty() && !writeMatrix(o.fileOut, C, n)) {
                std::cerr << "Error: cannot write " << o.fileOut << "\n";
                exitCode = 1;
            }
        }
        MPI_Type_free(&block);
        MPI_Type_free(&vec);
        MPI_Comm_free(&grid);
        MPI_Comm_free(&active);
    }
    MPI_Finalize();
    return exitCode;
}
