<#
  Misura se le otto strisce riempiono la colonna del mixer. Legge col GetDlgItem i
  rect dei controlli per riga (scritta di stato, meter, levetta e la sua scala in dB)
  e l'altezza del client: dalla distanza fra le righe e dall'ultima scala si vede in
  numeri se sotto Ch 8 resta un vuoto o se i decibel escono dalla finestra.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests/strip-fill.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class F1 {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  public static IntPtr FindMain(uint pid){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()=="CindyLooperMain"){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Box(IntPtr h, IntPtr owner){ RECT o; GetWindowRect(owner,out o);
    RECT r; if(h==IntPtr.Zero){return new int[]{-1,-1,-1,-1};} GetWindowRect(h,out r);
    return new int[]{r.L-o.L, r.T-o.T, r.R-o.L, r.B-o.T}; }
  // The frame of the window is not a constant: it is asked where the client actually
  // starts, so a control measured from the window top can be compared with the height
  // of the client without pretending the title bar is zero pixels.
  public static int ClientTop(IntPtr h){ RECT o; GetWindowRect(h,out o);
    POINT p = new POINT(); p.X = 0; p.Y = 0; ClientToScreen(h, ref p); return p.Y - o.T; }
}
"@

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Seconds 3
$h = [F1]::FindMain([uint32]$p.Id)
if ($h -eq [IntPtr]::Zero) { Write-Output 'FAIL: finestra non trovata'; Stop-Process -Id $p.Id -Force; exit 1 }

$cl = New-Object F1+RECT
[void][F1]::GetClientRect($h, [ref]$cl)
$clientH = $cl.B - $cl.T
Write-Output ("client: {0}x{1}" -f ($cl.R - $cl.L), $clientH)

$prev = -1
$lastScale = 0
$lastSlider = 0
for ($i = 0; $i -lt 8; $i++) {
  $st = [F1]::Box([F1]::GetDlgItem($h, 4200 + $i), $h)
  $me = [F1]::Box([F1]::GetDlgItem($h, 3600 + $i), $h)
  $sl = [F1]::Box([F1]::GetDlgItem($h, 3200 + $i), $h)
  $sc = [F1]::Box([F1]::GetDlgItem($h, 3250 + $i), $h)
  if ($i -gt 0 -and $st[1] -ge 0 -and $prev -ge 0) { $pitch = $st[1] - $prev } else { $pitch = 0 }
  $prev = $st[1]
  if ($sl[3] -gt $lastSlider) { $lastSlider = $sl[3] }
  if ($sc[3] -gt $lastScale) { $lastScale = $sc[3] }
  Write-Output ("Ch {0}: stato top={1} pitch={2} | meter {3}-{4} | levetta {5}-{6} | scala {7}-{8}" -f ($i + 1), $st[1], $pitch, $me[1], $me[3], $sl[1], $sl[3], $sc[1], $sc[3])
}
Write-Output ("ultima levetta finisce a {0}: la sua scala sotto, a {1}" -f $lastSlider, $lastScale)
# The marks are a window of their own under the fader: if the last one hangs out of
# the client the numbers are cut in half on the screen, and no screenshot of the
# strips above would ever show it.
$bottom = [F1]::ClientTop($h) + $clientH
if ($lastScale -le 0) {
  Write-Output 'FAIL: nessuna scala delle leve trovata'
} elseif ($lastScale -le $bottom) {
  Write-Output ("OK   la scala di Ch 8 sta dentro il client, che finisce a {0}: sopra restano {1} px" -f $bottom, ($bottom - $lastScale))
} else {
  Write-Output ("FAIL: la scala di Ch 8 esce dal client di {0} px" -f ($lastScale - $bottom))
}

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
