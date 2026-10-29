<#
  CindyLooper portable build.

  Downloads a pinned toolchain (Git, CMake, winlibs GCC) into work\, then
  configures and builds the project with CMake into bin\. Everything stays
  inside the repository: no administrator rights, no system installs and
  no permanent PATH changes (PATH is only extended for this process).

  Usage:
    .\scripts\build.ps1                 download tools if missing, then build
    .\scripts\build.ps1 -SetupOnly      only prepare work\tools
    .\scripts\build.ps1 -Force          re-download and re-extract everything
    .\scripts\build.ps1 -BuildType Debug
    .\scripts\build.ps1 -AsioTest       also build bin\asio-test.exe
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo', 'MinSizeRel')]
    [string]$BuildType = 'Release',

    [switch]$SetupOnly,
    [switch]$Force,
    [switch]$AsioTest
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$RepoRoot  = Split-Path -Parent $PSScriptRoot
$WorkDir   = Join-Path $RepoRoot 'work'
$ToolsDir  = Join-Path $WorkDir 'tools'
$DownloadDir = Join-Path $WorkDir 'downloads'
$BuildDir  = Join-Path $WorkDir 'build'
$BinDir    = Join-Path $RepoRoot 'bin'

# --------------------------------------------------------------- toolchain
# Pinned versions: bump the entries here (URL + file name) to upgrade.
# GCC comes from winlibs as a self-contained zip (UCRT runtime, POSIX threads).
$Toolchain = @(
    [pscustomobject]@{
        Name    = 'git'
        Version = '2.56.0.4'
        Url     = 'https://github.com/git-for-windows/git/releases/download/v2.56.0.windows.4/PortableGit-2.56.0.4-64-bit.7z.exe'
        File    = 'PortableGit-2.56.0.4-64-bit.7z.exe'
        Dir     = 'git'
        Exe     = 'cmd\git.exe'
        Kind    = 'sfx'
    },
    [pscustomobject]@{
        Name    = 'cmake'
        Version = '4.4.5'
        Url     = 'https://github.com/Kitware/CMake/releases/download/v4.4.5/cmake-4.4.5-windows-x86_64.zip'
        File    = 'cmake-4.4.5-windows-x86_64.zip'
        Dir     = 'cmake'
        Exe     = 'bin\cmake.exe'
        Kind    = 'zip'
    },
    [pscustomobject]@{
        Name    = 'gcc'
        Version = '16.2.0 (winlibs posix-seh, UCRT)'
        Url     = 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.zip'
        File    = 'winlibs-gcc-16.2.0-mingw-w64ucrt-14.0.0.zip'
        Dir     = 'mingw64'
        Exe     = 'bin\g++.exe'
        Kind    = 'zip'
    }
)

$GitExe   = Join-Path $ToolsDir 'git\cmd\git.exe'
$CMakeExe = Join-Path $ToolsDir 'cmake\bin\cmake.exe'
$MingwBin = Join-Path $ToolsDir 'mingw64\bin'
$MakeExe  = Join-Path $MingwBin 'mingw32-make.exe'
$GxxExe   = Join-Path $MingwBin 'g++.exe'

# ---------------------------------------------------------------- functions
function Write-Step([string]$Message) {
    Write-Host "==> $Message" -ForegroundColor Cyan
}

function Get-RemoteFile([string]$Url, [string]$Path) {
    $curl = Get-Command curl.exe -ErrorAction SilentlyContinue
    $part = "$Path.part"
    if (Test-Path -LiteralPath $part) { Remove-Item -LiteralPath $part -Force }

    if ($curl) {
        & $curl.Source -L --fail --retry 3 --retry-delay 2 -o $part $Url
        if ($LASTEXITCODE -ne 0) { throw "Download fallito (curl): $Url" }
    } else {
        Invoke-WebRequest -Uri $Url -OutFile $part -UseBasicParsing
    }
    Move-Item -LiteralPath $part -Destination $Path -Force
}

function Expand-ZipRoot([string]$Zip, [string]$Dest) {
    $tmp = Join-Path $DownloadDir ('tmp-' + [IO.Path]::GetFileNameWithoutExtension($Zip))
    if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null

    # bsdtar ships with Windows 10 1803+ and is far faster than Expand-Archive.
    $systemTar = Join-Path $env:SystemRoot 'System32\tar.exe'
    if (Test-Path -LiteralPath $systemTar) {
        & $systemTar -xf $Zip -C $tmp
        if ($LASTEXITCODE -ne 0) { throw "Estrazione fallita: $Zip" }
    } else {
        Expand-Archive -LiteralPath $Zip -DestinationPath $tmp -Force
    }

    $entries = @(Get-ChildItem -LiteralPath $tmp -Force)
    if ($entries.Count -ne 1 -or -not $entries[0].PSIsContainer) {
        throw "Struttura inattesa nell'archivio: $Zip"
    }
    if (Test-Path -LiteralPath $Dest) { Remove-Item -LiteralPath $Dest -Recurse -Force }
    Move-Item -LiteralPath $entries[0].FullName -Destination $Dest
    Remove-Item -LiteralPath $tmp -Recurse -Force
}

function Ensure-Toolchain {
    New-Item -ItemType Directory -Force -Path $ToolsDir, $DownloadDir | Out-Null

    foreach ($tool in $Toolchain) {
        $dest = Join-Path $ToolsDir $tool.Dir
        $exe  = Join-Path $dest $tool.Exe

        if (-not $Force -and (Test-Path -LiteralPath $exe)) {
            Write-Step "$($tool.Name) $($tool.Version) gia' presente"
            continue
        }

        $archive = Join-Path $DownloadDir $tool.File
        if ($Force -or -not (Test-Path -LiteralPath $archive)) {
            Write-Step "download $($tool.Name) $($tool.Version)"
            Get-RemoteFile $tool.Url $archive
            $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
            Write-Host "    sha256 $hash"
        }

        Write-Step "estrazione $($tool.Name) in $dest"
        if ($tool.Kind -eq 'sfx') {
            if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Recurse -Force }
            & $archive "-o$dest" -y | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Estrazione fallita: $archive" }
        } else {
            Expand-ZipRoot $archive $dest
        }

        if (-not (Test-Path -LiteralPath $exe)) {
            throw "Eseguibile non trovato dopo l'estrazione: $exe"
        }
    }
}

function Invoke-Build {
    if (-not (Test-Path -LiteralPath $GxxExe)) { throw "g++ non trovato: $GxxExe" }
    if (-not (Test-Path -LiteralPath $MakeExe)) { throw "mingw32-make non trovato: $MakeExe" }

    # CMake rejects "MinGW Makefiles" when sh.exe is reachable (e.g. launched
    # from a Git Bash session): drop those directories from this process only.
    $env:PATH = (($env:PATH -split ';') | Where-Object {
        $_ -and -not (Test-Path -LiteralPath (Join-Path $_ 'sh.exe'))
    }) -join ';'

    New-Item -ItemType Directory -Force -Path $BuildDir, $BinDir | Out-Null

    Write-Step "configure ($BuildType)"
    $configureArgs = @(
        '-S', $RepoRoot,
        '-B', $BuildDir,
        '-G', 'MinGW Makefiles',
        "-DCMAKE_BUILD_TYPE=$BuildType",
        "-DCMAKE_CXX_COMPILER=$GxxExe",
        "-DCMAKE_MAKE_PROGRAM=$MakeExe"
    )
    # Always pass the option explicitly, otherwise a previous -AsioTest
    # would stay enabled in the CMake cache.
    $configureArgs += ('-DCINDYLOOPER_BUILD_ASIO_TEST=' + $(if ($AsioTest) { 'ON' } else { 'OFF' }))
    & $CMakeExe @configureArgs
    if ($LASTEXITCODE -ne 0) { throw "Configurazione CMake fallita." }

    Write-Step 'build'
    & $CMakeExe --build $BuildDir --parallel
    if ($LASTEXITCODE -ne 0) { throw "Build fallita." }

    Write-Step 'verifica'
    $exe = Join-Path $BinDir 'cindylooper.exe'
    if (-not (Test-Path -LiteralPath $exe)) { throw "Output atteso mancante: $exe" }

    $imports = & (Join-Path $MingwBin 'objdump.exe') -p $exe |
        Select-String -Pattern 'DLL Name:\s*(\S+)' |
        ForEach-Object { $_.Matches[0].Groups[1].Value } |
        Sort-Object -Unique
    $runtime = @('libstdc++-6.dll', 'libgcc_s_seh-1.dll', 'libwinpthread-1.dll')
    $missing = @($imports | Where-Object { $runtime -contains $_ })
    if ($missing.Count -gt 0) {
        Write-Warning ("Il binario dipende da DLL MinGW non incluse: " + ($missing -join ', '))
    }

    $size = [math]::Round((Get-Item -LiteralPath $exe).Length / 1KB)
    Write-Step "fatto: $exe ($size KB)"
    Write-Host ("    import: " + ($imports -join ', '))
}

# ------------------------------------------------------------------- main
Ensure-Toolchain

# Process-local only: the compiler needs its own DLLs while it runs.
$env:PATH = "$MingwBin;$env:PATH"

Write-Step 'versioni toolchain'
& $GitExe --version
& $CMakeExe --version | Select-Object -First 1
& $GxxExe --version | Select-Object -First 1

if ($SetupOnly) {
    Write-Step "setup completato in $ToolsDir"
    return
}

Invoke-Build
