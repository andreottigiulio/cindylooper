<#
  Verifica che la scritta di stato di ogni strisca stia centrata nel suo riquadro.
  Il rect del controllo e' anche il riquadro (il colore infossato viene riempito su
  tutta l'area), quindi si misura da fuori: la superficie del controllo si legge con
  PrintWindow e si cercano la prima e l'ultima riga che contengono pixel chiari, che
  sono le lettere.  Se il testo tocca il bordo sopra o sotto, o se le due fasce non
  sono uguali, la scritta e' appoggiata in alto e i discendenti vengono tagliati.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\readout-centre.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type -ReferencedAssemblies System.Drawing, System.Drawing.Primitives @"
using System;using System.Text;using System.Drawing;using System.Runtime.InteropServices;
public class RC {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(Cb cb, IntPtr l);
  public delegate bool Cb(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Size(IntPtr c){ RECT r; GetWindowRect(c,out r); return new int[]{r.R-r.L, r.B-r.T}; }
  public static Bitmap Shot(IntPtr h){ int[] s = Size(h); if (s[0] <= 0 || s[1] <= 0) return null;
    var bmp = new Bitmap(s[0], s[1]); using (var g = Graphics.FromImage(bmp)) {
      IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
    return bmp; }
}
"@

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

$p = Start-Process -FilePath (Join-Path $RepoRoot 'bin\cindylooper.exe') -PassThru
$procId = [uint32]$p.Id
$h = [IntPtr]::Zero
for ($try = 0; $try -lt 40 -and $h -eq [IntPtr]::Zero; $try++) { Start-Sleep -Milliseconds 200
  $h = [RC]::Find($procId, 'CindyLooperMain') }
if ($h -eq [IntPtr]::Zero) { Write-Output 'FAIL: finestra principale assente'
  Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue; exit 1 }
Start-Sleep -Milliseconds 900

for ($i = 0; $i -lt 8; $i++) {
  $c = [RC]::GetDlgItem($h, 4200 + $i)
  if ($c -eq [IntPtr]::Zero) { Check ("pista " + ($i + 1)) $false 'la scritta di stato non c''e'; continue }
  $bmp = [RC]::Shot($c)
  if (-not $bmp) { Check ("pista " + ($i + 1)) $false 'superficie illeggibile'; continue }
  $first = -1; $last = -1
  for ($y = 0; $y -lt $bmp.Height; $y++) {
    $lit = 0
    for ($x = 2; $x -lt $bmp.Width - 2; $x++) {
      $px = $bmp.GetPixel($x, $y)
      if (($px.R + $px.G + $px.B) / 3 -gt 150) { $lit++ } }
    if ($lit -gt 0) { if ($first -lt 0) { $first = $y }; $last = $y }
  }
  $alto = $bmp.Height; $bmp.Dispose()
  $sopra = $first; $sotto = $alto - 1 - $last
  Check ("pista " + ($i + 1)) ($first -ge 0 -and $sopra -ge 2 -and $sotto -ge 2 -and [Math]::Abs($sopra - $sotto) -le 1) (
    "riquadro " + $alto + " px, testo righe $first-$last, sopra ${sopra} sotto ${sotto}")
}

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
if ($fail) { Write-Output ("==> FAIL: " + $fail + " checks"); exit 1 }
Write-Output '==> scritte di stato centrate'
