# Compila e lancia tests/meter-render.cpp, poi converte il BMP in PNG zoomato.
# Serve a vedere la rampa del meter senza un driver audio.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$gxx = Join-Path $root 'work/tools/mingw64/bin/g++.exe'
$out = Join-Path $PSScriptRoot 'out'
$exe = Join-Path $out 'meter-render.exe'
$bmp = Join-Path $out 'meter-render.bmp'
$png = Join-Path $out 'meter-render.png'

if (-not (Test-Path $gxx)) { throw "manca ${gxx}, lancia scripts/build.ps1" }
New-Item -ItemType Directory -Force -Path $out | Out-Null

& $gxx -std=c++17 -O1 (Join-Path $PSScriptRoot 'meter-render.cpp') -o $exe -lgdi32 -luser32 -ldwmapi
if ($LASTEXITCODE -ne 0) { throw "compilazione fallita" }
& $exe $bmp 0
if ($LASTEXITCODE -ne 0) { throw "render fallito" }

# Ricampiona a 2x senza interpolazione: i pixel del meter restano visibili.
Add-Type -AssemblyName System.Drawing
$src = [System.Drawing.Image]::FromFile($bmp)
$w = $src.Width; $h = $src.Height
$dst = New-Object System.Drawing.Bitmap ($w * 2), ($h * 2)
$g = [System.Drawing.Graphics]::FromImage($dst)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
$g.DrawImage($src, (New-Object System.Drawing.Rectangle 0, 0, ($w * 2), ($h * 2)),
             (New-Object System.Drawing.Rectangle 0, 0, $w, $h),
             [System.Drawing.GraphicsUnit]::Pixel)
$g.Dispose(); $src.Dispose()
$dst.Save($png, [System.Drawing.Imaging.ImageFormat]::Png); $dst.Dispose()
Write-Output "saved $png"
