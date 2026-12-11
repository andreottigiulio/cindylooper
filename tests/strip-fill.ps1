<#
  Misura se le otto strisce riempiono la colonna del mixer. Legge col GetDlgItem i
  rect dei tre controlli per riga (scritta di stato, meter, levetta) e l'altezza del
  client: dalla distanza fra le righe e dall'ultima levetta si vede in numeri se
  sotto Ch 8 resta un vuoto.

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
  public static IntPtr FindMain(uint pid){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()=="CindyLooperMain"){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Box(IntPtr h, IntPtr owner){ RECT o; GetWindowRect(owner,out o);
    RECT r; if(h==IntPtr.Zero){return new int[]{-1,-1,-1,-1};} GetWindowRect(h,out r);
    return new int[]{r.L-o.L, r.T-o.T, r.R-o.L, r.B-o.T}; }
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
$lastSlider = 0
for ($i = 0; $i -lt 8; $i++) {
  $st = [F1]::Box([F1]::GetDlgItem($h, 4200 + $i), $h)
  $me = [F1]::Box([F1]::GetDlgItem($h, 3600 + $i), $h)
  $sl = [F1]::Box([F1]::GetDlgItem($h, 3200 + $i), $h)
  if ($i -gt 0 -and $st[1] -ge 0 -and $prev -ge 0) { $pitch = $st[1] - $prev } else { $pitch = 0 }
  $prev = $st[1]
  if ($sl[3] -gt $lastSlider) { $lastSlider = $sl[3] }
  Write-Output ("Ch {0}: stato top={1} pitch={2} | meter {3}-{4} | levetta {5}-{6}" -f ($i + 1), $st[1], $pitch, $me[1], $me[3], $sl[1], $sl[3])
}
Write-Output ("ultima levetta finisce a {0} su client {1}: sotto restano {2} px" -f $lastSlider, $clientH, ($clientH - $lastSlider))

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
