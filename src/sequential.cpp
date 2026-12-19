// sequential.cpp - baseline: standard O(n^3) matrix multiplication, one core
// AI disclosure: this code was generated with Claude Code (Anthropic).
#include "common.h"
#include <chrono>

int main(int argc, char** argv) {
    Options o = parseOptions(argc, argv);
    if (o.help) { std::cout << usageText(); return 0; }
    Matrix A, B;
    int n = 0;
    if (o.error.empty()) o.error = loadInput(o, A, B, n);
    if (!o.error.empty()) { std::cerr << "Error: " << o.error << "\n" << usageText(); return 1; }

    Matrix C((size_t)n * n, 0.0);
    auto t0 = std::chrono::steady_clock::now();
    multiplyAdd(A.data(), B.data(), C.data(), n);
    auto t1 = std::chrono::steady_clock::now();
    double t = std::chrono::duration<double>(t1 - t0).count();

    if (!o.csv) {
        std::cout << "=== Sequential matrix multiplication ===\nMatrix size   : " << n << " x " << n << "\n";
        printMatrix("A", A, n); printMatrix("B", B, n); printMatrix("C = A x B", C, n);
    }
    report(o, "sequential", n, 1, 1, t, t, "reference");
    if (!o.fileOut.empty() && !writeMatrix(o.fileOut, C, n)) { std::cerr << "Error: cannot write " << o.fileOut << "\n"; return 1; }
    return 0;
}
