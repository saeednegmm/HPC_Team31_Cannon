# Linux / WSL: needs g++ and OpenMPI or MPICH
CXXFLAGS = -O3 -march=native -std=c++11 -Wall
all: bin/sequential bin/openmp_cannon bin/mpi_cannon
bin/sequential: src/sequential.cpp src/common.h | bin
	$(CXX) $(CXXFLAGS) $< -o $@
bin/openmp_cannon: src/openmp_cannon.cpp src/common.h | bin
	$(CXX) $(CXXFLAGS) -fopenmp $< -o $@
bin/mpi_cannon: src/mpi_cannon.cpp src/common.h | bin
	mpicxx $(CXXFLAGS) $< -o $@
bin:
	mkdir -p bin
clean:
	rm -rf bin
.PHONY: all clean
