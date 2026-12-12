<#
  Release guard: the shipped binary must not carry this machine's identity.
  Scans the ASCII/CP1252 strings of bin\cindylooper.exe (and any file passed in)
  for the username, home paths, build paths and share names, and fails on a hit.
  Nothing is hardcoded: the machine-specific patterns come from the environment.

  Usage:  .\tests\leak-check.ps1
          .\tests\leak-check.ps1 -Path work\dist\cindylooper-0.3.5-win64.zip
#>
param(
  [string]$Path = '',
  [string]$Root = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'

$targets = @()
if ($Path) {
  $targets += (Join-Path $Root $Path)
} else {
  $targets += (Join-Path $Root 'bin\cindylooper.exe')
  $readme = Join-Path $Root 'README.md'
  if (Test-Path $readme) { $targets += $readme }
}

# Short forms first: a username long enough to be a substring of a path is
# already covered by the path patterns, and a two-letter name would match noise.
# Short forms first: a username long enough to be a substring of a path is
# already covered by the path patterns, and a two-letter name would match noise.
# `work\tools` is deliberately absent: README.md documents the portable toolchain
# by that repo-relative name and it carries no machine identity.
$literal = @('C:\Users', 'Users\', '\AppData\', '\Documents\Qoder',
             'nas://', 'nas\', 'Robocopy', 'https://github.com/')
# Real regular expressions, kept as written. The UNC pattern needs a plausible
# path shape: with the fonts embedded as RCDATA the binary runs of a TrueType
# program contain `\NN\\NN\q`, which the old two-segment pattern read as a share.
# A real one is still caught here and by the literal `nas\` / computer-name
# patterns above, so tightening the shape removes noise, not coverage.
$regex = @('\.pdb$', '\\\\[a-z0-9_.\-]{3,}\\[a-z0-9_$][a-z0-9_$\-.]+')
if ($env:USERNAME -and $env:USERNAME.Length -ge 4) { $literal += $env:USERNAME }
if ($env:USERPROFILE -and $env:USERPROFILE -ne 'C:\Users\' + $env:USERNAME) {
  $literal += $env:USERPROFILE
}
if ($env:COMPUTERNAME -and $env:COMPUTERNAME.Length -ge 5) { $literal += $env:COMPUTERNAME }
# Backslashes are literal text here; matching them as regex would abort the run.
$patterns = @($literal | ForEach-Object { [regex]::Escape($_) }) + $regex

$hits = 0
foreach ($file in $targets) {
  if (-not (Test-Path $file)) { throw "manca $file" }
  # Reading as CP1252 keeps every byte mapped to one char, so a path cannot hide
  # in a decoding failure.
  $text = [Text.Encoding]::GetEncoding(1252).GetString([IO.File]::ReadAllBytes($file))
  Write-Output ("check: " + (Split-Path -Leaf $file) +
               ' ' + [math]::Round((Get-Item $file).Length / 1KB) + ' KB')
  foreach ($pattern in $patterns) {
    foreach ($match in [regex]::Matches($text, $pattern, 'IgnoreCase')) {
      $start = [Math]::Max(0, $match.Index - 40)
      $ctx = ($text.Substring($start, [Math]::Min(120, $text.Length - $start)) -replace '[^\x20-\x7E]', '.')
      Write-Output ("  LEAK '" + $pattern + "' @" + $match.Index + ': ' + $ctx)
      $hits++
    }
  }
}

if ($hits -gt 0) { Write-Output "==> perdite: $hits"; exit 1 }
Write-Output '==> nessuna perdita: nessun nome utente, percorso locale o share'
exit 0
