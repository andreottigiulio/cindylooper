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

  # "Ho capito" only hides the window, [?] on the main strip brings it back.
  $ok = [WinApi2]::GetDlgItem($s, 2101)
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
