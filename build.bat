@echo off
rem Run from "x64 Native Tools Command Prompt for VS 2022".
rem Needs MS-MPI (msmpisetup.exe and msmpisdk.msi); the SDK sets MSMPI_INC and MSMPI_LIB64.
cd /d "%~dp0"
if not exist bin mkdir bin
set FLAGS=/nologo /O2 /arch:AVX2 /EHsc /W3 /Fobin\
cl %FLAGS% src\sequential.cpp /Febin\sequential.exe || exit /b 1
cl %FLAGS% /openmp src\openmp_cannon.cpp /Febin\openmp_cannon.exe || exit /b 1
cl %FLAGS% /I"%MSMPI_INC%." src\mpi_cannon.cpp /Febin\mpi_cannon.exe /link /LIBPATH:"%MSMPI_LIB64%." msmpi.lib || exit /b 1
echo Build finished. Programs are in the bin folder.
