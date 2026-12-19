// common.h - helpers shared by the sequential, OpenMP and MPI programs
// Project #6: Parallel Cannon's Algorithm (Team 31)
// AI disclosure: this code was generated with Claude Code (Anthropic).
#ifndef COMMON_H
#define COMMON_H

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

typedef std::vector<double> Matrix;   // row-major, element (i,j) is m[i*n + j]

struct Options {
    int n = 0;                 // matrix size (n x n)
    int threads = 0;           // OpenMP only: 0 = all available
    int grid = 0;              // OpenMP only: blocks per side, 0 = automatic
    unsigned seed = 1;         // seed for the random input
    std::string fileA, fileB;  // optional input files
    std::string fileOut;       // optional output file
    bool verify = false;       // compare with the sequential result
    bool csv = false;          // print one machine-readable line only
    bool help = false;
    std::string error;         // not empty when the command line is wrong
};

inline const char* usageText() {
    return "Options:\n"
           "  -n N         matrix size, random input\n"
           "  -A f -B f    read A and B from text files (first value is n)\n"
           "  -o f         write C to a text file\n"
           "  -s SEED      random seed (default 1)\n"
           "  -t T         number of threads     (OpenMP program)\n"
           "  -q Q         blocks per grid side  (OpenMP program)\n"
           "  --verify     check the result against the sequential algorithm\n"
           "  --csv        print only: name,n,workers,grid,total_s,compute_s,check\n";
}

inline Options parseOptions(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--verify") { o.verify = true; continue; }
        if (a == "--csv")    { o.csv = true; continue; }
        if (a == "-h" || a == "--help") { o.help = true; continue; }
        if (i + 1 >= argc) { o.error = "unknown option or missing value: " + a; return o; }
        const char* v = argv[++i];
        if      (a == "-n") o.n = std::atoi(v);
        else if (a == "-t") o.threads = std::atoi(v);
        else if (a == "-q") o.grid = std::atoi(v);
        else if (a == "-s") o.seed = (unsigned)std::atoi(v);
        else if (a == "-A") o.fileA = v;
        else if (a == "-B") o.fileB = v;
        else if (a == "-o") o.fileOut = v;
        else { o.error = "unknown option: " + a; return o; }
    }
    if (o.help) return o;
    if (o.fileA.empty() != o.fileB.empty()) o.error = "-A and -B must be used together";
    else if (o.fileA.empty() && o.n <= 0)   o.error = "give a matrix size with -n, or files with -A and -B";
    else if (o.threads < 0 || o.grid < 0)   o.error = "-t and -q must be positive";
    return o;
}

// Small integer values keep every product and sum exact in double precision,
// so the parallel result can be compared with the sequential one exactly.
inline Matrix randomMatrix(int n, unsigned seed) {
    std::mt19937 gen(seed);
    Matrix m((size_t)n * n);
    for (double& x : m) x = (double)(gen() % 10);
    return m;
}

inline bool readMatrix(const std::string& path, Matrix& m, int& n) {
    std::ifstream f(path.c_str());
    if (!f || !(f >> n) || n <= 0) return false;
    m.assign((size_t)n * n, 0.0);
    for (double& x : m) if (!(f >> x)) return false;
    return true;
}

inline bool writeMatrix(const std::string& path, const Matrix& m, int n) {
    std::ofstream f(path.c_str());
    if (!f) return false;
    f << n << "\n" << std::setprecision(17);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            f << m[(size_t)i * n + j] << (j + 1 < n ? ' ' : '\n');
    f.flush();
    return f.good();
}

// Loads A and B from files, or generates them. Returns an error text or "".
inline std::string loadInput(const Options& o, Matrix& A, Matrix& B, int& n) {
    if (!o.fileA.empty()) {
        int nb = 0;
        if (!readMatrix(o.fileA, A, n))  return "cannot read matrix file " + o.fileA;
        if (!readMatrix(o.fileB, B, nb)) return "cannot read matrix file " + o.fileB;
        if (n != nb) return "A and B must have the same size";
    } else {
        n = o.n;
        A = randomMatrix(n, o.seed);
        B = randomMatrix(n, o.seed + 1);
    }
    return "";
}

inline void printMatrix(const char* name, const Matrix& m, int n) {
    if (n > 10) return;                    // only small matrices are readable
    std::cout << name << " =\n";
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) std::cout << std::setw(7) << m[(size_t)i * n + j];
        std::cout << "\n";
    }
}

// C += A * B for m x m row-major blocks.
// The i-k-j order walks A, B and C row by row, which is cache friendly and
// lets the compiler vectorise the inner loop. All three programs use this
// same kernel, so the comparison is fair.
inline void multiplyAdd(const double* A, const double* B, double* C, int m) {
    for (int i = 0; i < m; i++) {
        double* c = C + (size_t)i * m;
        for (int k = 0; k < m; k++) {
            const double a = A[(size_t)i * m + k];
            const double* b = B + (size_t)k * m;
            for (int j = 0; j < m; j++) c[j] += a * b[j];
        }
    }
}

// Returns "OK", "WRONG" or "-" (not requested).
inline const char* verifyResult(bool wanted, const Matrix& A, const Matrix& B,
                                const Matrix& C, int n) {
    if (!wanted) return "-";
    Matrix ref((size_t)n * n, 0.0);
    multiplyAdd(A.data(), B.data(), ref.data(), n);
    for (size_t i = 0; i < ref.size(); i++) {
        // the tolerance only matters for non-integer input files
        double diff = ref[i] > C[i] ? ref[i] - C[i] : C[i] - ref[i];
        double mag = ref[i] < 0 ? -ref[i] : ref[i];
        if (!(diff <= 1e-9 * (1.0 + mag))) return "WRONG";
    }
    return "OK";
}

inline void report(const Options& o, const char* name, int n, int workers, int grid,
                   double total, double compute, const char* check) {
    if (o.csv) {
        std::printf("%s,%d,%d,%d,%.6f,%.6f,%s\n", name, n, workers, grid, total, compute, check);
        return;
    }
    std::printf("Total time    : %.6f s\n", total);
    std::printf("Compute time  : %.6f s\n", compute);
    std::printf("Verification  : %s\n", check);
}

#endif
