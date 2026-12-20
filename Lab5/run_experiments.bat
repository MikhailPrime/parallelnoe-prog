@echo off
setlocal
python run_experiments.py
if errorlevel 1 exit /b 1
echo.
echo Experiment completed. See results\vector_utilization.csv
endlocal
