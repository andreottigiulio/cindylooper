<#
  CindyLooper clean.

  Removes generated files from the repository. By default it asks about the
  two groups separately (answer "s" to delete, Enter to keep):

    - compiled binaries: bin\, obj\, work\build and the legacy root exe
    - portable toolchain: work\tools\ and work\downloads\

  Usage:
    .\scripts\clean.ps1                 interactive, one question per group
    .\scripts\clean.ps1 -Binaries       delete binaries only, no questions
    .\scripts\clean.ps1 -Tools          delete the toolchain only
    .\scripts\clean.ps1 -All            delete everything
    .\scripts\clean.ps1 -All -WhatIf    only show what would be deleted

  Runtime settings (cindylooper.ini) are never touched.
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [switch]$Binaries,
    [switch]$Tools,
    [switch]$All
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$WorkDir  = Join-Path $RepoRoot 'work'

# Each group lists repository-relative targets.
$BinaryTargets = @(
    'bin',
    'obj',
    'work\build',
    'cindylooper.exe'      # legacy artifact from the old build.bat
)
$ToolTargets = @(
    'work\tools',
    'work\downloads'
)

function Write-Step([string]$Message) {
    Write-Host "==> $Message" -ForegroundColor Cyan
}

function Format-Size([long]$Bytes) {
    if ($Bytes -ge 1GB) { return ('{0:N1} GB' -f ($Bytes / 1GB)) }
    if ($Bytes -ge 1MB) { return ('{0:N1} MB' -f ($Bytes / 1MB)) }
    if ($Bytes -ge 1KB) { return ('{0:N0} KB' -f ($Bytes / 1KB)) }
    return "$Bytes B"
}

function Get-PathSize([string]$Path) {
    $item = Get-Item -LiteralPath $Path -Force
    if (-not $item.PSIsContainer) { return [long]$item.Length }
    $sum = (Get-ChildItem -LiteralPath $Path -Recurse -Force -File -ErrorAction SilentlyContinue |
            Measure-Object -Property Length -Sum).Sum
    if ($null -eq $sum) { return 0 }
    return [long]$sum
}

function Get-GroupItems([string[]]$RelativePaths) {
    $found = @()
    foreach ($rel in $RelativePaths) {
        $full = Join-Path $RepoRoot $rel
        if (Test-Path -LiteralPath $full) {
            $found += [pscustomobject]@{ Path = $full; Size = (Get-PathSize $full) }
        }
    }
    return $found
}

function Ask-YesNo([string]$Question) {
    Write-Host -NoNewline "$Question [s/N] "
    $answer = Read-Host
    Write-Host ''
    return ($answer -match '^(s|si|sì|y|yes)$')
}

function Remove-Group([string]$Name, [object[]]$Items) {
    if ($Items.Count -eq 0) {
        Write-Host "    $Name`: niente da eliminare."
        return [long]0
    }
    $total = [long]0
    foreach ($item in $Items) {
        # Refuse to touch anything outside the repository.
        $full = [IO.Path]::GetFullPath($item.Path)
        $prefix = $RepoRoot.TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
        if (-not $full.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Percorso fuori dal repository: $full"
        }

        $relative = $full.Substring($prefix.Length)
        Write-Host ("    {0}  ({1})" -f $relative, (Format-Size $item.Size))
        if ($PSCmdlet.ShouldProcess($relative, 'Elimina')) {
            Remove-Item -LiteralPath $full -Recurse -Force
            $total += [long]$item.Size
        }
    }
    return $total
}

# --------------------------------------------------------------- selection
$groups = @()

if ($All -or $Binaries -or $Tools) {
    if ($All -or $Binaries) { $groups += 'binaries' }
    if ($All -or $Tools)    { $groups += 'tools' }
} else {
    $binItems  = @(Get-GroupItems $BinaryTargets)
    $toolItems = @(Get-GroupItems $ToolTargets)

    $binSize  = [long]0; foreach ($i in $binItems)  { $binSize  += $i.Size }
    $toolSize = [long]0; foreach ($i in $toolItems) { $toolSize += $i.Size }

    Write-Step 'Cosa vuoi eliminare?'
    if ($binItems.Count -eq 0) {
        Write-Host '    (nessun eseguibile compilato trovato)'
    } elseif (Ask-YesNo ("Rimuovere gli eseguibili compilati (bin\, obj\, work\build) - {0}?" -f (Format-Size $binSize))) {
        $groups += 'binaries'
    }

    if ($toolItems.Count -eq 0) {
        Write-Host '    (nessuna toolchain portatile trovata)'
    } elseif (Ask-YesNo ("Rimuovere la toolchain portatile (work\tools, work\downloads) - {0}?" -f (Format-Size $toolSize))) {
        $groups += 'tools'
    }
}

if ($groups.Count -eq 0) {
    Write-Step 'Niente da fare.'
    return
}

# ------------------------------------------------------------------- clean
$totalFreed = [long]0

if ($groups -contains 'binaries') {
    Write-Step 'Eseguibili compilati'
    $totalFreed += Remove-Group 'binari' @(Get-GroupItems $BinaryTargets)
}

if ($groups -contains 'tools') {
    Write-Step 'Toolchain portatile'
    $totalFreed += Remove-Group 'toolchain' @(Get-GroupItems $ToolTargets)
}

# Drop work\ itself once it is empty.
if ((Test-Path -LiteralPath $WorkDir) -and
    @(Get-ChildItem -LiteralPath $WorkDir -Force).Count -eq 0) {
    if ($PSCmdlet.ShouldProcess('work', 'Elimina cartella vuota')) {
        Remove-Item -LiteralPath $WorkDir -Force
    }
}

if ($WhatIfPreference) {
    Write-Step 'Simulazione completata (nessun file eliminato).'
} else {
    Write-Step ("Pulizia completata: {0} liberati." -f (Format-Size $totalFreed))
}
