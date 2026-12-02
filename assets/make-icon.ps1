param([string]$OutIco, [string]$PreviewPng)

Add-Type -AssemblyName System.Drawing

function New-IconBitmap([int]$s) {
  $bmp = New-Object Drawing.Bitmap($s, $s, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g.Clear([Drawing.Color]::Transparent)

  # Rounded-square background with vertical gradient.
  $m = [single]($s * 0.02)
  $r = [single]($s * 0.22)
  $d = [single](2 * $r)
  $path = New-Object Drawing.Drawing2D.GraphicsPath
  $path.AddArc($m, $m, $d, $d, 180, 90)
  $path.AddArc($s - $m - $d, $m, $d, $d, 270, 90)
  $path.AddArc($s - $m - $d, $s - $m - $d, $d, $d, 0, 90)
  $path.AddArc($m, $s - $m - $d, $d, $d, 90, 90)
  $path.CloseFigure()

  $rect = New-Object Drawing.RectangleF(0, 0, $s, $s)
  $bg = New-Object Drawing.Drawing2D.LinearGradientBrush(
    $rect,
    [Drawing.Color]::FromArgb(255, 44, 186, 170),
    [Drawing.Color]::FromArgb(255, 8, 62, 58),
    [Drawing.Drawing2D.LinearGradientMode]::Vertical)
  $g.FillPath($bg, $path)

  $borderW = [single][Math]::Max(0.8, $s * 0.018)
  $border = New-Object Drawing.Pen([Drawing.Color]::FromArgb(80, 224, 248, 240), $borderW)
  $g.DrawPath($border, $path)

  # Loop arrow: thick cream arc + triangular head.
  $thick = [single][Math]::Max(1.6, $s * 0.105)
  $pen = New-Object Drawing.Pen([Drawing.Color]::FromArgb(255, 246, 239, 219), $thick)
  $pen.StartCap = [Drawing.Drawing2D.LineCap]::Round
  $pen.EndCap = [Drawing.Drawing2D.LineCap]::Round
  $arcRect = New-Object Drawing.RectangleF(
    ([single]($s * 0.20)), ([single]($s * 0.20)),
    ([single]($s * 0.60)), ([single]($s * 0.60)))
  $g.DrawArc($pen, $arcRect, 35, 285)

  $cx = [single]($s * 0.50)
  $cy = [single]($s * 0.50)
  $rad = [single]($s * 0.30)
  $a = 320 * [Math]::PI / 180
  $ex = $cx + $rad * [Math]::Cos($a)
  $ey = $cy + $rad * [Math]::Sin($a)
  $tx = -[Math]::Sin($a)
  $ty = [Math]::Cos($a)
  $nx = -$ty
  $ny = $tx

  $tip = New-Object Drawing.PointF(
    ([single]($ex + $tx * $s * 0.085)), ([single]($ey + $ty * $s * 0.085)))
  $b1 = New-Object Drawing.PointF(
    ([single]($ex + $nx * $s * 0.070 - $tx * $s * 0.015)),
    ([single]($ey + $ny * $s * 0.070 - $ty * $s * 0.015)))
  $b2 = New-Object Drawing.PointF(
    ([single]($ex - $nx * $s * 0.070 - $tx * $s * 0.015)),
    ([single]($ey - $ny * $s * 0.070 - $ty * $s * 0.015)))
  $cream = New-Object Drawing.SolidBrush([Drawing.Color]::FromArgb(255, 246, 239, 219))
  $g.FillPolygon($cream, [Drawing.PointF[]]@($tip, $b1, $b2))

  $g.Dispose()
  return $bmp
}

function Get-BmpFrame([Drawing.Bitmap]$bmp) {
  $s = $bmp.Width
  $rect = New-Object Drawing.Rectangle(0, 0, $s, $s)
  $data = $bmp.LockBits($rect, [Drawing.Imaging.ImageLockMode]::ReadOnly,
                        [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $stride = $data.Stride
  $buf = New-Object byte[] ($stride * $s)
  [Runtime.InteropServices.Marshal]::Copy($data.Scan0, $buf, 0, $buf.Length)
  $bmp.UnlockBits($data)

  $maskStride = [int]([Math]::Floor(($s + 31) / 32) * 4)
  $ms = New-Object IO.MemoryStream
  $bw = New-Object IO.BinaryWriter($ms)
  $bw.Write([uint32]40)                      # biSize
  $bw.Write([int32]$s)                       # biWidth
  $bw.Write([int32]($s * 2))                 # biHeight (XOR + AND)
  $bw.Write([uint16]1)                       # biPlanes
  $bw.Write([uint16]32)                      # biBitCount
  $bw.Write([uint32]0)                       # BI_RGB
  $bw.Write([uint32]($s * $s * 4 + $maskStride * $s))
  $bw.Write([int32]0)
  $bw.Write([int32]0)
  $bw.Write([uint32]0)
  $bw.Write([uint32]0)

  for ($y = $s - 1; $y -ge 0; $y--) {
    $bw.Write($buf, $y * $stride, $s * 4)
  }
  $zeros = New-Object byte[] ($maskStride * $s)
  $bw.Write($zeros, 0, $zeros.Length)
  $bw.Flush()
  return $ms.ToArray()
}

function Get-PngFrame([Drawing.Bitmap]$bmp) {
  $ms = New-Object IO.MemoryStream
  $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png)
  return $ms.ToArray()
}

$sizes = @(16, 24, 32, 48, 64, 128, 256)
$frames = @()
foreach ($s in $sizes) {
  $bmp = New-IconBitmap $s
  if ($s -ge 256) {
    $bytes = Get-PngFrame $bmp
    $isPng = $true
  } else {
    $bytes = Get-BmpFrame $bmp
    $isPng = $false
  }
  $frames += @{ Size = $s; Bytes = $bytes; Png = $isPng }
  if ($s -eq 256 -and $PreviewPng) {
    $bmp.Save($PreviewPng, [Drawing.Imaging.ImageFormat]::Png)
  }
  $bmp.Dispose()
}

$out = New-Object IO.MemoryStream
$bw = New-Object IO.BinaryWriter($out)
$bw.Write([uint16]0)          # reserved
$bw.Write([uint16]1)          # type = icon
$bw.Write([uint16]$frames.Count)

$offset = 6 + 16 * $frames.Count
foreach ($f in $frames) {
  $s = [int]$f.Size
  $bytes = [byte[]]$f.Bytes
  if ($s -ge 256) { $wb = 0 } else { $wb = $s }
  $bw.Write([byte]$wb)
  $bw.Write([byte]$wb)
  $bw.Write([byte]0)
  $bw.Write([byte]0)
  $bw.Write([uint16]1)
  $bw.Write([uint16]32)
  $bw.Write([uint32]$bytes.Length)
  $bw.Write([uint32]$offset)
  $offset += $bytes.Length
}
foreach ($f in $frames) {
  $bw.Write([byte[]]$f.Bytes)
}
$bw.Flush()

[IO.File]::WriteAllBytes($OutIco, $out.ToArray())
Write-Output ("wrote {0} ({1} bytes)" -f $OutIco, $out.Length)
