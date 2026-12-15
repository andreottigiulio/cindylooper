<#
  Grabs the windows from the SCREEN (not PrintWindow) so the pixels are the ones
  the user actually sees: a control whose thumb never gets painted looks fine in a
  PrintWindow capture and broken here.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\window-shot.ps1 [-Theme Blu]

  Il mixer si apre gia' con le sue otto piste, quindi le strisce create prima di
  ShowWindow sono quelle che si vedono: lo screenshot le controlla tutte.
  -Theme scrive il vestito nel file INI prima di avviare, cosi' la schermata arriva
  gia' vestita: e' il modo onesto di fotografare un tema senza premere pulsanti che
  possono aprire un finestrino modale in mezzo allo scatto.
#>
param([string]$Theme = '')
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
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern uint GetPrivateProfileStringW(string sec, string key, string def, StringBuilder outv, uint size, string file);
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern bool WritePrivateProfileStringW(string sec, string key, string val, string file);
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
  // The program can have several windows open at once (options, help). One of them
  // is photographed at a time: the others of the same process get hidden, so the
  // pixels are the window asked for and not whatever happened to be above it.
  public static int HideOthers(uint pid, IntPtr keep) {
    int n = 0;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p != pid || h == keep || !IsWindowVisible(h)) return true;
      ShowWindow(h, 0);   // SW_HIDE
      ++n; return true;
    }, IntPtr.Zero);
    return n;
  }
  // Puts the window where nothing can be on top of it and returns the handle the
  // desktop really sees at a point inside it: proof before trusting the pixels.
  public static IntPtr LiftAndProbe(IntPtr h, int x, int y) {
    ShowWindow(h, 5);                                   // SW_SHOW
    SetForegroundWindow(h);
    SetWindowPos(h, (IntPtr)(-1), x, y, 0, 0, 0x0001 | 0x0040);  // NOSIZE | SHOWWINDOW
    POINT pt = new POINT(); pt.X = x + 20; pt.Y = y + 20;
    return WindowFromPoint(pt);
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
$ini = Join-Path $RepoRoot 'bin\cindylooper.ini'
$work = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $work)) { New-Item -ItemType Directory -Path $work | Out-Null }

# The suit lives in the ini next to the executable: remember what was there so the
# run leaves the machine exactly as it found it.
$iniBackup = $null
if (Test-Path $ini) { $iniBackup = [IO.File]::ReadAllBytes($ini) }
if ($Theme -ne '') {
  if (-not $iniBackup) { [IO.File]::WriteAllBytes($ini, [byte[]]@()) }
  [Shot]::WritePrivateProfileStringW('Display', 'Theme', $Theme, $ini) | Out-Null
  [Shot]::WritePrivateProfileStringW($null, $null, $null, $ini) | Out-Null   # flush to disk
  Write-Output ("tema richiesto: " + $Theme)
}

$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1800
$h = [Shot]::Find([uint32]$p.Id, 'CindyLooperMain')
if (-not $h) { Write-Output 'FAIL: finestra principale non trovata'; Stop-Process -Id $p.Id -Force; exit 1 }

# Nessuna strisca da aggiungere: la macchina le ha gia' tutte e otto.
$png = Join-Path $work 'main-screen.png'
$strips = 0
for ($i = 0; $i -lt 8; $i++) {
  if ([Shot]::GetDlgItem($h, 3000 + $i) -ne [IntPtr]::Zero) { $strips++ }
}
Write-Output ("piste all'avvio: " + $strips)
if ([Shot]::GetDlgItem($h, 1005) -ne [IntPtr]::Zero) { Write-Output 'FAIL: esiste ancora Aggiungi canale' }
if ([Shot]::GetDlgItem($h, 4400) -ne [IntPtr]::Zero) { Write-Output 'FAIL: esiste ancora il selettore UNDO' }

# Le preferenze si cercano prima di nascondere tutto: Find vuole una finestra
# visibile, e dopo lo scatto della principale la si dovra' solo far ricomparire.
$ho = [Shot]::Find([uint32]$p.Id, 'CindyLooperOptions')
Write-Output ('finestre nascoste per lo scatto: ' + [Shot]::HideOthers([uint32]$p.Id, $h))
$under = [Shot]::LiftAndProbe($h, 40, 40)
if ($under -ne $h) { Write-Output ('FAIL: sopra al punto c''e'' ' + $under + ' invece della principale') }
Start-Sleep -Milliseconds 400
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

# La colonna di sinistra dalla sua ultima riga (One shot) al readout sessione, cioe'
# tutto il blocco del sequencer: i bordi vengono dai rect dei controlli, quindi il
# ritaglio segue il pannello quando cresce.
$rowShot = [Shot]::Screen($h)
$rowTop = [Shot]::TopOf($h, 2123)
$rowBot = [Shot]::TopOf($h, 1004)
$rowRight = [Shot]::LeftOf($h, 3000)
if ($rowTop -lt 0 -or $rowBot -lt 0 -or $rowRight -lt 0) {
  Write-Output 'FAIL: il ritaglio della colonna non ha i suoi controlli'
} else {
  $row = [Shot]::Zoom($rowShot, 0, $rowTop, $rowRight, ($rowBot - $rowTop + 6), 2)
  $rowPng = Join-Path $work 'left-column.png'
  $row.Save($rowPng, [System.Drawing.Imaging.ImageFormat]::Png)
  $row.Dispose()
  Write-Output ("saved " + $rowPng + " (" + $rowRight + "x" + ($rowBot - $rowTop + 6) + " da y=" + $rowTop + ")")
}
$rowShot.Dispose()

# Le preferenze, stesse condizioni: la finestra esiste da sola, si fotografa da sola.
if ($ho -ne [IntPtr]::Zero) {
  [Shot]::HideOthers([uint32]$p.Id, $ho) | Out-Null
  $underOpt = [Shot]::LiftAndProbe($ho, 60, 60)
  if ($underOpt -ne $ho) { Write-Output ('FAIL: sopra alle preferenze c''e'' ' + $underOpt) }
  Start-Sleep -Milliseconds 300
  $optPng = Join-Path $work 'options-screen.png'
  [Shot]::Screen($ho).Save($optPng, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Output ("saved " + $optPng)
  if ([Shot]::GetDlgItem($ho, 2140) -eq [IntPtr]::Zero) { Write-Output 'FAIL: il selettore temi non c''e' }
} else {
  Write-Output 'NOTA: preferenze non aperte, nessuna foto delle opzioni'
}

Stop-Process -Id $p.Id -Force
# Rimette a posto il file delle preferenze senza mai lasciarlo assente: se c'era,
# torna la sua copia byte-per-byte; se non c'era e lo abbiamo creato noi per il
# tema, sparisce insieme all'iniezione. Cancellarlo sempre, come faceva qui,
# si mangiava le impostazioni dell'utente a ogni giro.
if ($iniBackup) { [IO.File]::WriteAllBytes($ini, $iniBackup) }
elseif ($Theme -ne '' -and (Test-Path $ini)) { Remove-Item $ini -Force }
Write-Output 'done'
