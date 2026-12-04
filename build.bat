@echo off
REM Alternative MSVC build. Run from "x64 Native Tools Command Prompt for VS".
REM Portable toolchain (no Visual Studio needed): use build.cmd instead.
REM Optional: set ASIOSDK to an SDK root containing common\ and host\.
setlocal
if "%ASIOSDK%"=="" set "ASIOSDK=%~dp0ASIOSDK"
if not exist "%ASIOSDK%\common\asio.cpp" (
  echo ASIOSDK non valida: %ASIOSDK%
  exit /b 1
)
if not exist obj mkdir obj
if not exist bin mkdir bin

rc /nologo /I"%~dp0" /fo obj\app.res app.rc
if errorlevel 1 (echo BUILD FALLITO & exit /b 1)

cl /nologo /W3 /O2 /EHsc /MT /D_CRT_SECURE_NO_WARNINGS /wd4267 ^
  /I"%ASIOSDK%\common" /I"%ASIOSDK%\host" /I"%ASIOSDK%\host\pc" ^
  src\main.cpp obj\app.res ^
  "%ASIOSDK%\common\asio.cpp" ^
  "%ASIOSDK%\host\asiodrivers.cpp" ^
  "%ASIOSDK%\host\pc\asiolist.cpp" ^
  /Fo:obj\ /Fe:bin\cindylooper.exe ^
  /link /SUBSYSTEM:WINDOWS ole32.lib user32.lib gdi32.lib advapi32.lib ^
  comctl32.lib shell32.lib mfplat.lib mfreadwrite.lib mfuuid.lib wininet.lib

if errorlevel 1 (echo BUILD FALLITO & exit /b 1)
echo Build OK: bin\cindylooper.exe
