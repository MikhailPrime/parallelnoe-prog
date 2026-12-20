@echo off
setlocal
cd /d "%~dp0"

echo Checking CUDA compiler...
where nvcc >nul 2>nul
if errorlevel 1 (
    echo ERROR: nvcc was not found. Install NVIDIA CUDA Toolkit.
    exit /b 1
)

where cl >nul 2>nul
if errorlevel 1 (
    echo ERROR: cl.exe was not found. Open a Visual Studio Developer Command Prompt.
    exit /b 1
)

echo Compiling for NVIDIA Turing architecture (sm_75)...
nvcc -O2 -std=c++17 -arch=sm_75 main.cu -o matrix.exe
if errorlevel 1 (
    echo ERROR: CUDA compilation failed.
    exit /b 1
)

echo Build completed: matrix.exe
