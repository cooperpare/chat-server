@echo off
setlocal
cd /d "%~dp0"

set "PATH=C:\msys64\ucrt64\bin;%PATH%"

if not exist "C:\msys64\ucrt64\bin\g++.exe" (
    echo MSYS2 UCRT64 compiler not found.
    echo Please follow the installation instructions in README.md.
    exit /b 1
)

cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc -DUSE_TLS=OFF

if errorlevel 1 exit /b 1

cmake --build build

if errorlevel 1 exit /b 1

echo Build successful.