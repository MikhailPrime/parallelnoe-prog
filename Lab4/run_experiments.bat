@echo off
setlocal
cd /d "%~dp0"

call build.bat
if errorlevel 1 exit /b 1

echo.
echo Installing/checking Python dependencies...
py -m pip install -r requirements.txt
if errorlevel 1 (
    echo ERROR: Could not install Python dependencies.
    exit /b 1
)

echo.
echo Running CUDA experiments...
py experiment.py --exe matrix.exe --sizes 200 400 800 1200 1600 2000 --blocks 8x8 16x16 32x32 --repeats 3
if errorlevel 1 (
    echo ERROR: Experiments failed.
    exit /b 1
)

echo.
echo Experiments completed. See the results folder.
