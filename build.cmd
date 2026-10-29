@echo off
REM Portable build entry point: prepares work\tools on first run, then builds into bin\.
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1" %*
if errorlevel 1 (
  echo.
  echo BUILD FALLITA
  exit /b 1
)
exit /b 0
