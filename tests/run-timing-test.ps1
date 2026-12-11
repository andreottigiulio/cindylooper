<#
  Builds and runs the headless timing harness (tests\timing-test.cpp).

  The harness compiles src\main.cpp itself, so it drives the real ASIO
  callback and the real grid/quantize/count-in code with a synthetic clock
  and needs no audio device. The portable toolchain created by
  scripts\build.ps1 must exist (work\tools\mingw64).

  Usage:  .\tests\run-timing-test.ps1
#>
$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$MingwBin = Join-Path $RepoRoot 'work\tools\mingw64\bin'
$Gxx      = Join-Path $MingwBin 'g++.exe'
$Sdk      = Join-Path $RepoRoot 'ASIOSDK'
$OutExe   = Join-Path $RepoRoot 'tests\out\timing-test.exe'

if (-not (Test-Path -LiteralPath $Gxx)) {
    throw "Toolchain mancante: $Gxx  (lancia prima scripts\build.ps1)"
}
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutExe) | Out-Null

# Built one element per line: a multi-line @('a'+expr, 'b'+expr) literal would
# collapse into a single space-joined string and g++ would ignore every -I.
$includes = @()
$includes += '-I' + (Join-Path $RepoRoot 'src')
$includes += '-I' + (Join-Path $Sdk 'common')
$includes += '-I' + (Join-Path $Sdk 'host')
$includes += '-I' + (Join-Path $Sdk 'host\pc')
$includes += '-I' + (Join-Path $Sdk 'asio')

$sources  = @()
$sources += (Join-Path $RepoRoot 'tests\timing-test.cpp')
$sources += (Join-Path $Sdk 'common\asio.cpp')
$sources += (Join-Path $Sdk 'host\asiodrivers.cpp')
$sources += (Join-Path $Sdk 'host\pc\asiolist.cpp')

$libs = @('-lwinmm','-lole32','-luser32','-lgdi32','-ladvapi32','-lshell32',
          '-lcomctl32','-ldwmapi','-lwininet','-lmfplat','-lmfreadwrite','-lmfuuid','-luuid')

Write-Host '==> compila harness' -ForegroundColor Cyan
& $Gxx -std=c++17 -O2 -DIEEE754_64FLOAT=1 -D_CRT_SECURE_NO_WARNINGS `
      @includes @sources @libs -o $OutExe
if ($LASTEXITCODE -ne 0) { throw 'Compilazione del harness fallita.' }

Write-Host '==> esegue harness' -ForegroundColor Cyan
& $OutExe
$code = $LASTEXITCODE
if ($code -eq 0) { Write-Host '==> timing: tutto ok' -ForegroundColor Green }
else { Write-Host "==> timing: fallimento ($code)" -ForegroundColor Red }
exit $code
