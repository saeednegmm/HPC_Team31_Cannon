@echo off
rem Windows build with MinGW-w64 GCC (tested with w64devkit, GCC 16.2).
rem Needs g++ on the PATH and MS-MPI: msmpisetup.exe and msmpisdk.msi.
rem The SDK sets MSMPI_INC and MSMPI_LIB64.
cd /d "%~dp0"
if not exist bin mkdir bin
set FLAGS=-O3 -march=native -std=c++11 -Wall -static
g++ %FLAGS% src\sequential.cpp -o bin\sequential.exe || exit /b 1
g++ %FLAGS% -fopenmp src\openmp_cannon.cpp -o bin\openmp_cannon.exe || exit /b 1
g++ %FLAGS% -I"%MSMPI_INC%." src\mpi_cannon.cpp "%MSMPI_LIB64%msmpi.lib" -o bin\mpi_cannon.exe || exit /b 1
echo Build finished. Programs are in the bin folder.
