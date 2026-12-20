@echo off
setlocal
cd /d "%~dp0"

if not exist matrix.exe (
    echo ERROR: matrix.exe not found. Run build.bat first.
    exit /b 1
)

py generate.py 200
if errorlevel 1 exit /b 1

matrix.exe --block-x 16 --block-y 16
if errorlevel 1 exit /b 1

py check.py
if errorlevel 1 exit /b 1
