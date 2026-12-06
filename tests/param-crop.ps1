<#
  Crops the "Value (Bold: default)" column out of the rendered parameter page so
  the default of MEASURE and LOOP SYNC can be read from the bold, which the
  text extraction loses.

  The PNG is a two-up spread: the page is printed twice side by side, so only
  the left half is used and the crop is taken as a fraction of that half.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests/param-crop.ps1
#>
param([int]$Scale = 4)
Add-Type -AssemblyName System.Drawing
$RepoRoot = Split-Path -Parent $PSScriptRoot
$src = Join-Path $RepoRoot 'work\manuals\pg3.png'
$out = Join-Path $RepoRoot 'tests\out'
if (-not (Test-Path $out)) { New-Item -ItemType Directory -Path $out | Out-Null }

$img = [System.Drawing.Image]::FromFile($src)
$half = [int]($img.Width / 2)
Write-Output ('pagina: ' + $img.Width + 'x' + $img.Height + ' (meta ' + $half + ')')

# Fractions of the left half: the table starts under the header band and the
# Parameter/Value columns are the first ~35% of the width.
$crops = @(
  @{ n = 'measure';  fx = 0.00; fy = 0.06; fw = 0.36; fh = 0.20 },
  @{ n = 'loopsync'; fx = 0.00; fy = 0.24; fw = 0.36; fh = 0.20 }
)
foreach ($c in $crops) {
  $rx = [int]($c.fx * $half); $rw = [int]($c.fw * $half)
  $ry = [int]($c.fy * $img.Height); $rh = [int]($c.fh * $img.Height)
  $bmp = New-Object System.Drawing.Bitmap ($rw * $Scale), ($rh * $Scale)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
  $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
  $g.DrawImage($img,
    (New-Object System.Drawing.Rectangle 0, 0, ($rw * $Scale), ($rh * $Scale)),
    (New-Object System.Drawing.Rectangle $rx, $ry, $rw, $rh),
    [System.Drawing.GraphicsUnit]::Pixel)
  $p = Join-Path $out ('param-' + $c.n + '.png')
  $bmp.Save($p)
  $g.Dispose(); $bmp.Dispose()
  Write-Output ('saved ' + $p + ' (' + $rw + 'x' + $rh + ' da ' + $rx + ',' + $ry + ')')
}
$img.Dispose()
