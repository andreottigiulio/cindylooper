<#
  Builds the release archive: bin\cindylooper.exe + README.md only, so no
  local cindylooper.ini (and therefore no machine-specific paths) ships.

  Usage:  .\scripts\make-zip.ps1        (version below)
#>
param([string]$Version = '0.3.2')

$ErrorActionPreference = 'Stop'
$root  = Split-Path -Parent $PSScriptRoot
$stage = Join-Path $root 'work\dist\stage'
$zip   = Join-Path $root ('work\dist\cindylooper-' + $Version + '-win64.zip')

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
$folder = Join-Path $stage ('cindylooper-' + $Version + '-win64')
New-Item -ItemType Directory -Path $folder -Force | Out-Null
Copy-Item (Join-Path $root 'bin\cindylooper.exe') $folder
Copy-Item (Join-Path $root 'README.md') (Join-Path $folder 'README.md')
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path $folder -DestinationPath $zip

Write-Output ('zip: ' + (Split-Path -Leaf $zip) + ' ' +
             [math]::Round((Get-Item $zip).Length / 1KB) + ' KB')
Add-Type -AssemblyName System.IO.Compression.FileSystem
$a = [IO.Compression.ZipFile]::OpenRead($zip)
$a.Entries | ForEach-Object { Write-Output ('  ' + $_.FullName + '  ' + $_.Length) }
$a.Dispose()
