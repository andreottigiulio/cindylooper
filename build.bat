@echo off
REM Build with MSVC — run from "x64 Native Tools Command Prompt for VS".
REM Set ASIOSDK to the SDK root (folder containing common\ and host\).
setlocal
if "%ASIOSDK%"=="" set ASIOSDK=C:\asiosdk
if not exist obj mkdir obj

cl /nologo /W3 /O2 /EHsc /MD /D_CRT_SECURE_NO_WARNINGS /wd4267 ^
  /I"%ASIOSDK%\common" /I"%ASIOSDK%\host" /I"%ASIOSDK%\host\pc" ^
  src\main.cpp ^
  "%ASIOSDK%\common\asio.cpp" ^
  "%ASIOSDK%\host\asiodrivers.cpp" ^
  "%ASIOSDK%\host\pc\asiolist.cpp" ^
  /Fo:obj\ /Fe:cindylooper.exe ^
  /link /SUBSYSTEM:WINDOWS ole32.lib user32.lib gdi32.lib advapi32.lib

if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo Build OK: cindylooper.exe

cindylooper.exe