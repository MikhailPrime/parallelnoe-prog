@echo off
setlocal
where cl >nul 2>nul
if errorlevel 1 (
  echo ERROR: cl.exe was not found.
  echo Open "x64 Native Tools Command Prompt for VS 2026" and run build.bat again.
  exit /b 1
)
for %%W in (2 4 8 16) do (
  echo Building VECTOR_WIDTH=%%W ...
  cl /nologo /EHsc /O2 /std:c++17 /DVECTOR_WIDTH=%%W main.cpp CS149intrin.cpp logger.cpp /Fe:myexp_w%%W.exe
  if errorlevel 1 exit /b 1
)
echo Build completed.
endlocal
