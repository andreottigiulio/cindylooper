@echo off
REM Removes build output and the portable toolchain; asks per group unless flags are given.
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\clean.ps1" %*
if errorlevel 1 (
  echo.
  echo PULIZIA FALLITA
  exit /b 1
)
exit /b 0
