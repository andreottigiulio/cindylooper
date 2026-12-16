<#
  La finestra si puo' trascinare: questo saggio verifica che a seguirla siano le
  piste e non la colonna del tempo. Misura il passo delle strisce, l'angolo della
  casella BPM e il fondo dell'ultima scala dei decibel a tre altezze diverse (base,
  tirata piu' in basso, massimizzata) e chiede che il passo non scenda mai sotto
  quello che una striscia ha bisogno di mostrare.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests/resize-ui.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class R1 {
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
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll", EntryPoint="GetWindowLongW")] public static extern int GetWindowLong(IntPtr h, int idx);
  public static IntPtr FindMain(uint pid){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()=="CindyLooperMain"){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Box(IntPtr h, IntPtr owner){ RECT o; GetWindowRect(owner,out o);
    RECT r; if(h==IntPtr.Zero){return new int[]{-1,-1,-1,-1};} GetWindowRect(h,out r);
    return new int[]{r.L-o.L, r.T-o.T, r.R-o.L, r.B-o.T}; }
  public static int ClientTop(IntPtr h){ RECT o; GetWindowRect(h,out o);
    POINT p = new POINT(); p.X = 0; p.Y = 0; ClientToScreen(h, ref p); return p.Y - o.T; }
  public static int ClientH(IntPtr h){ RECT c; GetClientRect(h,out c); return c.B - c.T; }
  public static int Style(IntPtr h){ return GetWindowLong(h, -16); }
}
"@

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

# Che cosa la finestra mostra adesso, in numeri: il passo di una striscia (la
# distanza fra la prima e l'ultima diviso sette righe), l'angolo alto della colonna
# del tempo e il fondo dell'ultima scala dei decibel.
function Measure-Window([IntPtr]$h) {
  $s0 = [R1]::Box([R1]::GetDlgItem($h, 4200), $h)
  $s7 = [R1]::Box([R1]::GetDlgItem($h, 4207), $h)
  $sc = [R1]::Box([R1]::GetDlgItem($h, 3257), $h)
  $bpm = [R1]::Box([R1]::GetDlgItem($h, 2013), $h)
  return @{ row = [Math]::Round(($s7[1] - $s0[1]) / 7); top7 = $s7[1]; scale7 = $sc[3]
           scaleH = ($sc[3] - $sc[1]); bpmTop = $bpm[1]
           client = [R1]::ClientH($h); frame = [R1]::ClientTop($h) + [R1]::ClientH($h) }
}

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Seconds 3
$h = [R1]::FindMain([uint32]$p.Id)
if ($h -eq [IntPtr]::Zero) { Write-Output 'FAIL: finestra non trovata'; Stop-Process -Id $p.Id -Force; exit 1 }

# Il bordo trascinabile e' la richiesta: senza di esso la finestra e' quella che e'.
$st = [R1]::Style($h)
Check "la finestra si puo' allargare" (($st -band 0x40000) -ne 0) ("stile=0x" + ('{0:X8}' -f $st))

$base = Measure-Window $h
Write-Output ("base: client {0} px, passo {1} px, Ch 8 top {2}, scala {3} px fino a {4}" -f $base.client, $base.row, $base.top7, $base.scaleH, $base.scale7)
Check "la scala di Ch 8 sta dentro il client" ($base.scale7 -le $base.frame) ("scala=" + $base.scale7 + " client fino a " + $base.frame)
# Una banda di scala alta zero non e' una scala: e' il segno che la striscia e stata
# messa giu' con un layout non calcolato.
Check "la scala di Ch 8 ha una banda sua" ($base.scaleH -ge 16) ("altezza=" + $base.scaleH)

# ------------------------------------------------------- tirata piu' in basso
$want = $base.client + 120
$rc = New-Object R1+RECT
[void][R1]::GetWindowRect($h, [ref]$rc)
# SWP_NOMOVE (2) | SWP_NOZORDER (0x40): la si allarga senza spostarla.
[void][R1]::SetWindowPos($h, [IntPtr]::Zero, 0, 0, $rc.R - $rc.L, ($rc.B - $rc.T + 120), 0x0002 -bor 0x0040)
Start-Sleep -Milliseconds 500
$up = Measure-Window $h
Write-Output ("allargata: client {0} px, passo {1} px, Ch 8 top {2}, scala {3} px fino a {4}" -f $up.client, $up.row, $up.top7, $up.scaleH, $up.scale7)
Check "il client ha guadagnato i 120 px" ($up.client -ge $want - 4) ("client=" + $up.client + " voluto>=" + $want)
Check "il passo delle piste segue la finestra" ($up.row -gt $base.row) ("passo " + $base.row + " -> " + $up.row)
# La colonna del tempo non si tocca: chi suona non deve rincorrere i pulsanti che
# ha gia' trovato con le mani.
Check "la colonna del tempo resta al suo posto" ($up.bpmTop -eq $base.bpmTop) ("BPM top " + $base.bpmTop + " -> " + $up.bpmTop)
Check "allargata, la scala di Ch 8 resta dentro" ($up.scale7 -le $up.frame) ("scala=" + $up.scale7 + " client fino a " + $up.frame)
Check "allargata, la scala ha ancora la sua banda" ($up.scaleH -ge 16) ("altezza=" + $up.scaleH)
Check "le piste non si sovrappongono" ($up.top7 -gt $base.top7) ("Ch 8 top " + $base.top7 + " -> " + $up.top7)

# ------------------------------------------------------- massimizzata
[void][R1]::ShowWindow($h, 3)             # SW_SHOWMAXIMIZED
Start-Sleep -Milliseconds 600
$mx = Measure-Window $h
Write-Output ("massimizzata: client {0} px, passo {1} px, scala {2} px fino a {3}" -f $mx.client, $mx.row, $mx.scaleH, $mx.scale7)
Check "massimizzata le piste riempiono la finestra" ($mx.row -gt $up.row) ("passo " + $up.row + " -> " + $mx.row)
Check "massimizzata, la scala di Ch 8 sta ancora dentro" ($mx.scale7 -le $mx.frame) ("scala=" + $mx.scale7 + " client fino a " + $mx.frame)
[void][R1]::ShowWindow($h, 9)             # SW_RESTORE
Start-Sleep -Milliseconds 500

# ------------------------------------------------------- schiacciata sotto il minimo
# Qui la finestra dice no: 320 px non li prende, perche' WM_GETMINMAXINFO e' chiesto
# anche da SetWindowPos. E' la prova che il minimo non e' una cortesia del layout ma
# un bordo vero, quello che la mano trova trascinando.
$rc = New-Object R1+RECT
[void][R1]::GetWindowRect($h, [ref]$rc)
[void][R1]::SetWindowPos($h, [IntPtr]::Zero, 0, 0, $rc.R - $rc.L, 320, 0x0002 -bor 0x0040)
Start-Sleep -Milliseconds 500
$sq = Measure-Window $h
Write-Output ("voluta a 320 px: client {0} px, passo {1} px, scala {2} px fino a {3}" -f $sq.client, $sq.row, $sq.scaleH, $sq.scale7)
Check "sotto il minimo la finestra non ci sta" ($sq.client -ge $base.client) ("client=" + $sq.client + " base=" + $base.client)
Check "sotto il minimo il passo non si stringe" ($sq.row -ge $base.row) ("passo " + $sq.row + " contro la base " + $base.row)
Check "sotto il minimo le piste restano una sotto l'altra" ($sq.top7 -gt $base.top7 - 1) ("Ch 8 top " + $base.top7 + " -> " + $sq.top7)
Check "sotto il minimo la scala non viene cancellata" ($sq.scaleH -ge 16) ("altezza=" + $sq.scaleH)

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
if ($fail -eq 0) { Write-Output '==> ridimensionamento: tutto ok'; exit 0 }
Write-Output ("==> FAIL: " + $fail + " checks"); exit 1
