<#
  Grabs the main window from the SCREEN (not PrintWindow) so the pixels are the
  ones the user actually sees: a control whose thumb never gets painted looks
  fine in a PrintWindow capture and broken here.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\window-shot.ps1 [-Channels 3]

  -Channels N clicks "Aggiungi canale" N times, so the strips are built while
  the window is already visible: that is when a trackbar can end up painted
  without its thumb.
#>
param([int]$Channels = 0)
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Text;using System.Drawing;using System.Runtime.InteropServices;
public class Shot {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(Cb cb, IntPtr l);
  public delegate bool Cb(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetWindowDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
  [DllImport("gdi32.dll")] public static extern IntPtr SelectObject(IntPtr dc, IntPtr obj);
  [DllImport("gdi32.dll")] public static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int xs, int ys, int op);
  [DllImport("gdi32.dll")] public static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] public static extern bool DeleteDC(IntPtr dc);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int idx);
  [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(POINT p);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  public static IntPtr Find(uint pid, string cls) {
    IntPtr f = IntPtr.Zero;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p != pid || !IsWindowVisible(h)) return true;
      var sb = new StringBuilder(256); GetClassNameW(h, sb, 256);
      if (sb.ToString() == cls) { f = h; return false; }
      return true;
    }, IntPtr.Zero);
    return f;
  }
  // Copies what is on the screen inside the window rectangle, frame included.
  public static Bitmap Screen(IntPtr h) {
    RECT r; GetWindowRect(h, out r);
    int w = r.R - r.L, hh = r.B - r.T;
    IntPtr screen = GetWindowDC(IntPtr.Zero);
    IntPtr mem = CreateCompatibleDC(screen);
    IntPtr bmp = CreateCompatibleBitmap(screen, w, hh);
    SelectObject(mem, bmp);
    BitBlt(mem, 0, 0, w, hh, screen, r.L, r.T, 0x00CC0020);
    Bitmap outBmp = Image.FromHbitmap(bmp);
    DeleteObject(bmp); DeleteDC(mem); ReleaseDC(IntPtr.Zero, screen);
    return outBmp;
  }
  // Window-space y of a child control, so a crop can follow the layout instead
  // of hard-coding a pixel that breaks the next time the panel grows.
  public static int TopOf(IntPtr parent, int id) {
    IntPtr c = GetDlgItem(parent, id);
    if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr);
    RECT pr; GetWindowRect(parent, out pr);
    return cr.T - pr.T;
  }
  // Same for x: the mixer column moved, so the crop must ask the control where
  // it is rather than trusting a constant.
  public static int LeftOf(IntPtr parent, int id) {
    IntPtr c = GetDlgItem(parent, id);
    if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr);
    RECT pr; GetWindowRect(parent, out pr);
    return cr.L - pr.L;
  }
  // Crops and enlarges so a 13 px thumb is actually readable in the picture.
  public static Bitmap Zoom(Bitmap src, int x, int y, int w, int hh, int scale) {
    Bitmap dst = new Bitmap(w * scale, hh * scale);
    using (Graphics g = Graphics.FromImage(dst)) {
      g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
      g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
      g.DrawImage(src, new Rectangle(0, 0, w * scale, hh * scale),
                  new Rectangle(x, y, w, hh), GraphicsUnit.Pixel);
    }
    return dst;
  }
}
"@

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$work = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $work)) { New-Item -ItemType Directory -Path $work | Out-Null }

$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1800
$h = [Shot]::Find([uint32]$p.Id, 'CindyLooperMain')
if (-not $h) { Write-Output 'FAIL: finestra principale non trovata'; Stop-Process -Id $p.Id -Force; exit 1 }

# Two extra strips, so several sliders are created after the window is visible.
$png = Join-Path $work 'main-screen.png'
if ($Channels -gt 0) {
  $add = [Shot]::GetDlgItem($h, 1005)              # IDC_BTN_ADD_CH
  $bmClick = [UInt32]0x00F5                        # BM_CLICK
  for ($i = 0; $i -lt $Channels; $i++) {
    [Shot]::SendMessage($add, $bmClick, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 300
  }
  Write-Output ("strisce aggiunte: " + $Channels)
}
# Put the window where nothing can be on top of it, and prove it is really the
# window under that point before trusting the pixels.
[Shot]::ShowWindow($h, 1) | Out-Null            # SW_SHOWNORMAL
[Shot]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 400
$top = [IntPtr](-1)                               # HWND_TOPMOST, only for the shot
$flagsShow = [uint32](0x0001 -bor 0x0040)        # SWP_NOSIZE | SWP_SHOWWINDOW
[Shot]::SetWindowPos($h, $top, 40, 40, 0, 0, $flagsShow) | Out-Null
Start-Sleep -Milliseconds 500
$notop = [IntPtr](0)
$flagsKeep = [uint32](0x0001 -bor 0x0002 -bor 0x0010)   # NOSIZE | NOMOVE | NOZORDER
[Shot]::SetWindowPos($h, $notop, 0, 0, 0, 0, $flagsKeep) | Out-Null
$pt = New-Object Shot+POINT
$pt.X = 60; $pt.Y = 60
$under = [Shot]::WindowFromPoint($pt)
Write-Output ('window sotto (60,60): ' + $under + ' (atteso ' + $h + ')')

# Same instance, same instant: which grid slots are really visible?
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Text;using System.Runtime.InteropServices;
public class Vis {
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
}
"@
$line = ''
for ($i = 0; $i -lt 8; $i++) {
  $c = [Vis]::GetDlgItem($h, (2020 + $i))
  $line += ('slot' + ($i + 1) + '=' + [Vis]::IsWindowVisible($c) + ' ')
}
Write-Output $line
[Shot]::Screen($h).Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
Write-Output ("saved " + $png)
Write-Output ('window: ' + (Get-Item $png).Length + ' bytes')

# The mixer column only, from where the first strip's fader actually is: 60 px
# to its left is the "Ch N" label, and the column runs to the window edge.
$shot = [Shot]::Screen($h)
$x = [Shot]::LeftOf($h, 3200)          # IDC_CH_SLIDER_BASE
$y = [Shot]::TopOf($h, 3200)
Write-Output ("colonna piste a (" + $x + "," + $y + ")")
if ($x -lt 0 -or $y -lt 0) { Write-Output 'FAIL: slider canale 1 assente'; $shot.Dispose(); Stop-Process -Id $p.Id -Force; exit 1 }
$zoom = [Shot]::Zoom($shot, [Math]::Max(0, $x - 60), [Math]::Max(0, $y - 20), ($shot.Width - $x + 52), ($shot.Height - [Math]::Max(0, $y - 20)), 2)
$shot.Dispose()
$zoomPng = Join-Path $work 'sliders-zoom.png'
$zoom.Save($zoomPng, [System.Drawing.Imaging.ImageFormat]::Png)
$zoom.Dispose()
Write-Output ("saved " + $zoomPng)

Stop-Process -Id $p.Id -Force
Write-Output 'done'
