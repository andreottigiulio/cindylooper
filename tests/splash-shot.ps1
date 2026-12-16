# Verifies the first-run guide window: it must appear when no cindylooper.ini
# exists, the "Ho capito" button hides it, and [?] on the main window reopens it.
# Screenshot goes to tests\out\splash.png. The real ini is put back at the end.
param([string]$Exe = '')

Add-Type -ReferencedAssemblies System.Drawing @"
using System;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public class WinApi2 {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("user32.dll")] public static extern IntPtr MonitorFromWindow(IntPtr h, uint flags);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern bool GetMonitorInfo(IntPtr m, ref MONITORINFOEXI i);
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
  public struct MONITORINFOEXI {
    public int cbSize; public RECT rcMonitor; public RECT rcWork; public int dwFlags;
    [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szDevice; }
  // Il desktop utile del monitor dove la finestra sta davvero: la barra delle
  // applicazioni e' li' che la guida non deve finire.
  public static int[] Box(IntPtr h) { RECT r; GetWindowRect(h, out r); return new int[]{r.L,r.T,r.R,r.B}; }
  public static int[] Work(IntPtr h) {    MONITORINFOEXI mi = new MONITORINFOEXI(); mi.cbSize = System.Runtime.InteropServices.Marshal.SizeOf(typeof(MONITORINFOEXI));
    if (!GetMonitorInfo(MonitorFromWindow(h, 2), ref mi)) return new int[]{0,0,1920,1080};
    return new int[]{mi.rcWork.L, mi.rcWork.T, mi.rcWork.R, mi.rcWork.B}; }
  public static IntPtr Find(uint pid, string cls, bool visibleOnly) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p != pid) return true;
      if (visibleOnly && !IsWindowVisible(h)) return true;
      var sb = new StringBuilder(256); GetClassNameW(h, sb, 256);
      if (sb.ToString() == cls) { found = h; return false; }
      return true;
    }, IntPtr.Zero);
    return found;
  }
  public static string Text(IntPtr h) {
    var sb = new StringBuilder(512); GetWindowTextW(h, sb, 512); return sb.ToString();
  }
  public static Bitmap Grab(IntPtr h) {
    RECT r; GetWindowRect(h, out r);
    int w = r.R - r.L, hh = r.B - r.T;
    var bmp = new Bitmap(w, hh, PixelFormat.Format32bppArgb);
    using (Graphics g = Graphics.FromImage(bmp)) {
      IntPtr dc = g.GetHdc();
      PrintWindow(h, dc, 2);
      g.ReleaseHdc(dc);
    }
    return bmp;
  }
}
"@

$root = Split-Path -Parent $PSScriptRoot
if (-not $Exe) { $Exe = Join-Path $root 'bin\cindylooper.exe' }
$out  = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $out)) { New-Item -ItemType Directory -Path $out | Out-Null }
$ini  = Join-Path (Split-Path -Parent $Exe) 'cindylooper.ini'
$bak  = Join-Path $out 'cindylooper.ini.bak'

# No saved settings is what a first run means, so hide an existing ini and
# restore it afterwards.
$moved = $false
if (Test-Path -LiteralPath $ini) { Move-Item -LiteralPath $ini $bak -Force; $moved = $true }

$p = Start-Process -FilePath $Exe -PassThru
Start-Sleep -Milliseconds 2000

$fail = 0
$s = [WinApi2]::Find([uint32]$p.Id, 'CindyLooperSplash', $true)
if (-not $s) { Write-Output 'FAIL: la guida non appare al primo avvio'; $fail = 1 }
else {
  Write-Output ('splash title: ' + [WinApi2]::Text($s))
  $bmp = [WinApi2]::Grab($s)
  $png = Join-Path $out 'splash.png'
  $bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
  Write-Output "saved: $png"

  # La guida deve starci, nel desktop utile: alta quanto lo schermo vuol dire che
  # meta' dei passi non si leggono e la finestra non lo dice.
  $b = [WinApi2]::Box($s)
  $wk = [WinApi2]::Work($s)
  Write-Output ("guida " + ($b[2]-$b[0]) + "x" + ($b[3]-$b[1]) + " a " + $b[0] + "," + $b[1] +
                "  desktop utile " + ($wk[2]-$wk[0]) + "x" + ($wk[3]-$wk[1]))
  if ($b[0] -lt $wk[0] -or $b[1] -lt $wk[1] -or $b[2] -gt $wk[2] -or $b[3] -gt $wk[3]) {
    Write-Output 'FAIL: la guida esce dal desktop utile'; $fail = 1 }
  if (($b[3]-$b[1]) -gt ($wk[3]-$wk[1]) - 40) {
    Write-Output "FAIL: la guida e' alta quasi quanto il desktop"; $fail = 1 }

  # "Ho capito" solo nasconde la finestra, [?] sulla striscia principale la riporta su.
  $ok = [WinApi2]::GetDlgItem($s, 2101)
  $ob = [WinApi2]::Box($ok)
  if ($ob[3] -gt $b[3] -or $ob[2] -gt $b[2]) { Write-Output 'FAIL: "Ho capito" fuori dalla finestra'; $fail = 1 }
  [WinApi2]::PostMessageW($ok, 0x00F5, [IntPtr]0, [IntPtr]0) | Out-Null
  Start-Sleep -Milliseconds 400
  $hidden = -not [WinApi2]::IsWindowVisible($s)
  Write-Output ("hidden after 'Ho capito': $hidden")
  if (-not $hidden) { Write-Output 'FAIL: il pulsante non nasconde la guida'; $fail = 1 }

  $m = [WinApi2]::Find([uint32]$p.Id, 'CindyLooperMain', $true)
  $help = [WinApi2]::GetDlgItem($m, 1008)
  if (-not $help) { Write-Output 'FAIL: pulsante ? mancante' ; $fail = 1 }
  else {
    [WinApi2]::PostMessageW($help, 0x00F5, [IntPtr]0, [IntPtr]0) | Out-Null
    Start-Sleep -Milliseconds 500
    $again = [WinApi2]::IsWindowVisible($s)
    Write-Output ("visible after [?]: $again")
    if (-not $again) { Write-Output 'FAIL: [?] non riapre la guida'; $fail = 1 }
  }
  [WinApi2]::PostMessageW($s, 0x0010, [IntPtr]0, [IntPtr]0) | Out-Null
}

$o = [WinApi2]::Find([uint32]$p.Id, 'CindyLooperOptions', $true)
Write-Output ("options open on first run: " + [bool]$o)

[WinApi2]::PostMessageW([WinApi2]::Find([uint32]$p.Id, 'CindyLooperMain', $false), 0x0010, [IntPtr]0, [IntPtr]0) | Out-Null
Start-Sleep -Milliseconds 1200
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }

if ($moved) { Move-Item -LiteralPath $bak $ini -Force }
elseif (Test-Path -LiteralPath $ini) { Remove-Item -LiteralPath $ini -Force }

if ($fail) { Write-Output '==> splash: FAIL'; exit 1 }
Write-Output '==> splash: tutto ok'
