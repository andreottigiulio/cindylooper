$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type -ReferencedAssemblies System.Drawing @"
using System;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public class WinApi {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  public static IntPtr Find(uint pid, string cls) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p != pid || !IsWindowVisible(h)) return true;
      var sb = new StringBuilder(256); GetClassNameW(h, sb, 256);
      if (sb.ToString() == cls) { found = h; return false; }
      return true;
    }, IntPtr.Zero);
    return found;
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

$exe = "$RepoRoot\bin\cindylooper.exe"
$out = "$RepoRoot\tests\out\options-ui.png"
$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1200
$h = [WinApi]::Find([uint32]$p.Id, "CindyLooperMain")
if (-not $h) { Write-Output "main window not found"; exit 1 }
[void][WinApi]::SendMessageW($h, 0x111, [IntPtr]1001, [IntPtr]0)
Start-Sleep -Milliseconds 900
$o = [WinApi]::Find([uint32]$p.Id, "CindyLooperOptions")
if (-not $o) { Write-Output "options window not found"; exit 1 }
$cmb = [WinApi]::GetDlgItem($o, 2011)
[void][WinApi]::SendMessageW($cmb, 0x14E, [IntPtr]0, [IntPtr]0)   # CB_SETCURSEL 0 = 16 ms
[WinApi]::Grab($o) | ForEach-Object { $_.Save($out, [System.Drawing.Imaging.ImageFormat]::Png) }
Write-Output "saved $out"
[void][WinApi]::PostMessageW($o, 0x10, [IntPtr]0, [IntPtr]0)
Start-Sleep -Milliseconds 200
[void][WinApi]::PostMessageW($h, 0x10, [IntPtr]0, [IntPtr]0)
Start-Sleep -Milliseconds 600
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Write-Output "closed"
