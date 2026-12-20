@echo off
setlocal
if not exist myexp_w4.exe (
  echo Executable not found. Run build.bat first.
  exit /b 1
)
myexp_w4.exe -s 10000
endlocal
